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

// The records of the file. A file header that appears again in the middle (two files joined, as a restore of
// the state directory did) starts a new run of records there; without that every record after it would be read
// shifted. clean tells whether the file is one header followed by whole records.
QByteArray Store::records(bool *clean) const
{
    *clean = true;
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray head = header(m_recordSize);
    const QByteArray all = f.readAll();
    if (!all.startsWith(head)) {
        qWarning("%s: unknown format, not loaded", qPrintable(m_path));
        return {};
    }
    QByteArray out;
    qsizetype pos = kHeaderSize;
    while (pos < all.size()) {
        qsizetype next = all.indexOf(head, pos);
        if (next < 0)
            next = all.size();
        else
            *clean = false;
        const qsizetype whole = (next - pos) / m_recordSize * m_recordSize;
        if (whole != next - pos)
            *clean = false;
        out.append(all.constData() + pos, whole);
        pos = next + (next < all.size() ? kHeaderSize : 0);
    }
    return out;
}

bool Store::write(const QByteArray &data) const
{
    QSaveFile out(m_path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(header(m_recordSize));
    out.write(data);
    return out.commit();
}

bool Store::load(Ring *ring) const
{
    if (!QFile::exists(m_path))
        return false;
    bool clean = true;
    QByteArray data = records(&clean);
    const qint64 n = std::min<qint64>(data.size() / m_recordSize, qint64(std::min(m_keep, ring->capacity())));
    data = data.right(n * m_recordSize);
    if (!clean) {
        qWarning("%s: joined files, written anew with %lld records", qPrintable(m_path), static_cast<long long>(n));
        write(data);
    }
    for (qint64 i = 0; i < n; ++i)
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
    bool clean = true;
    const QByteArray data = records(&clean);
    const qint64 n = std::min<qint64>(data.size() / m_recordSize, qint64(m_keep));
    return write(data.right(n * m_recordSize));
}

} // namespace vigil
