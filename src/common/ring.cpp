// SPDX-License-Identifier: GPL-2.0-or-later
#include "ring.h"

#include <atomic>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace vigil {

namespace {
constexpr char kMagic[8] = {'V', 'I', 'G', 'I', 'L', 'R', 'B', '1'};
constexpr uint32_t kVersion = 1;
}

Ring::~Ring()
{
    close();
}

void Ring::close()
{
    if (m_header)
        munmap(m_header, m_mapSize);
    m_header = nullptr;
    m_slots = nullptr;
    m_mapSize = 0;
}

bool Ring::create(const QString &path, uint32_t recordSize, uint64_t capacity)
{
    close();
    const QByteArray p = path.toLocal8Bit();
    int fd = ::open(p.constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0)
        return false;
    fchmod(fd, 0644);
    const size_t size = sizeof(RingHeader) + size_t(recordSize) * capacity;
    struct stat st {};
    fstat(fd, &st);
    bool reuse = false;
    if (size_t(st.st_size) == size) {
        RingHeader h {};
        if (pread(fd, &h, sizeof(h), 0) == ssize_t(sizeof(h)) && !memcmp(h.magic, kMagic, 8)
            && h.version == kVersion && h.recordSize == recordSize && h.capacity == capacity
            && h.flushed <= h.written)
            reuse = true;
    }
    if (!reuse && (ftruncate(fd, 0) || ftruncate(fd, off_t(size)))) {
        ::close(fd);
        return false;
    }
    void *map = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    ::close(fd);
    if (map == MAP_FAILED)
        return false;
    m_header = static_cast<RingHeader *>(map);
    m_slots = static_cast<unsigned char *>(map) + sizeof(RingHeader);
    m_mapSize = size;
    m_recordSize = recordSize;
    m_capacity = capacity;
    m_reused = reuse;
    if (!reuse) {
        m_header->version = kVersion;
        m_header->recordSize = recordSize;
        m_header->capacity = capacity;
        m_header->written = 0;
        m_header->flushed = 0;
        std::atomic_thread_fence(std::memory_order_release);
        memcpy(m_header->magic, kMagic, 8);
    }
    return true;
}

bool Ring::openReadOnly(const QString &path)
{
    close();
    const QByteArray p = path.toLocal8Bit();
    int fd = ::open(p.constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    RingHeader h {};
    struct stat st {};
    if (pread(fd, &h, sizeof(h), 0) != ssize_t(sizeof(h)) || memcmp(h.magic, kMagic, 8)
        || h.version != kVersion || fstat(fd, &st)
        || size_t(st.st_size) != sizeof(RingHeader) + size_t(h.recordSize) * h.capacity) {
        ::close(fd);
        return false;
    }
    const size_t size = size_t(st.st_size);
    void *map = mmap(nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
    ::close(fd);
    if (map == MAP_FAILED)
        return false;
    m_header = static_cast<RingHeader *>(map);
    m_slots = static_cast<unsigned char *>(map) + sizeof(RingHeader);
    m_mapSize = size;
    m_recordSize = h.recordSize;
    m_capacity = h.capacity;
    m_reused = true;
    return true;
}

uint64_t Ring::written() const
{
    return std::atomic_ref<uint64_t>(m_header->written).load(std::memory_order_acquire);
}

uint64_t Ring::flushed() const
{
    return m_header->flushed;
}

void Ring::setFlushed(uint64_t n)
{
    m_header->flushed = n;
}

uint64_t Ring::first() const
{
    const uint64_t w = written();
    return w > m_capacity ? w - m_capacity : 0;
}

void Ring::append(const void *record)
{
    const uint64_t n = m_header->written;
    memcpy(m_slots + (n % m_capacity) * m_recordSize, record, m_recordSize);
    std::atomic_ref<uint64_t>(m_header->written).store(n + 1, std::memory_order_release);
}

uint64_t Ring::read(uint64_t from, uint64_t to, QByteArray *out) const
{
    out->clear();
    const uint64_t w = written();
    to = std::min(to, w);
    from = std::max(from, w > m_capacity ? w - m_capacity : 0);
    if (from >= to)
        return to;
    out->resize(qsizetype((to - from) * m_recordSize));
    for (uint64_t i = from; i < to; ++i)
        memcpy(out->data() + (i - from) * m_recordSize, m_slots + (i % m_capacity) * m_recordSize,
               m_recordSize);
    // The writer may have wrapped around while we copied; the slot of record
    // w2 (being written next) holds w2 - capacity and is not safe either.
    const uint64_t w2 = written();
    const uint64_t safe = w2 + 1 > m_capacity ? w2 + 1 - m_capacity : 0;
    if (safe > from) {
        const uint64_t drop = std::min(safe, to) - from;
        out->remove(0, qsizetype(drop * m_recordSize));
        from += drop;
    }
    return from;
}

} // namespace vigil
