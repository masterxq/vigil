// SPDX-License-Identifier: GPL-2.0-or-later
#include "store.h"

#include <QFile>
#include <QLoggingCategory>
#include <QSaveFile>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace vigil {

namespace {
constexpr char kMagic[8] = {'V', 'I', 'G', 'I', 'L', 'L', 'G', '1'};
constexpr int kHeaderSize = 16;

QByteArray header(uint32_t recordSize)
{
    QByteArray h(kHeaderSize, '\0');
    memcpy(h.data(), kMagic, 8);
    memcpy(h.data() + 8, &recordSize, 4);
    return h;
}
}

Store::Store(const QString &path, uint32_t recordSize, uint64_t keep)
    : m_path(path)
    , m_recordSize(recordSize)
    , m_keep(keep)
{
}

bool Store::load(Ring *ring) const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    if (f.read(kHeaderSize) != header(m_recordSize)) {
        qWarning("%s: unknown format, not loaded", qPrintable(m_path));
        return false;
    }
    const qint64 records = (f.size() - kHeaderSize) / m_recordSize;
    const qint64 n = std::min<qint64>(records, qint64(std::min(m_keep, ring->capacity())));
    if (!f.seek(kHeaderSize + (records - n) * m_recordSize))
        return false;
    const QByteArray data = f.read(n * m_recordSize);
    for (qint64 i = 0; i + 1 <= qint64(data.size() / m_recordSize); ++i)
        ring->append(data.constData() + i * m_recordSize);
    ring->setFlushed(ring->written());
    return true;
}

bool Store::flush(Ring *ring) const
{
    const uint64_t from = std::max(ring->flushed(), ring->first());
    const uint64_t to = ring->written();
    if (from >= to)
        return true;
    QByteArray data;
    ring->read(from, to, &data);
    const QByteArray p = m_path.toLocal8Bit();
    int fd = ::open(p.constData(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (fd < 0)
        return false;
    struct stat st {};
    fstat(fd, &st);
    if (st.st_size < kHeaderSize) {
        if (ftruncate(fd, 0)) {
            ::close(fd);
            return false;
        }
        data.prepend(header(m_recordSize));
    }
    const char *d = data.constData();
    qsizetype left = data.size();
    while (left > 0) {
        ssize_t n = ::write(fd, d, size_t(left));
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        d += n;
        left -= n;
    }
    fdatasync(fd);
    const qint64 size = qint64(st.st_size) + data.size();
    ::close(fd);
    ring->setFlushed(to);
    if (size > kHeaderSize + qint64(2 * m_keep * m_recordSize))
        compact();
    return true;
}

bool Store::compact() const
{
    QFile in(m_path);
    if (!in.open(QIODevice::ReadOnly))
        return false;
    const qint64 records = (in.size() - kHeaderSize) / m_recordSize;
    const qint64 n = std::min<qint64>(records, qint64(m_keep));
    in.seek(kHeaderSize + (records - n) * m_recordSize);
    QSaveFile out(m_path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(header(m_recordSize));
    out.write(in.read(n * m_recordSize));
    return out.commit();
}

} // namespace vigil
