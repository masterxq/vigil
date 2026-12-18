// SPDX-License-Identifier: GPL-2.0-or-later
// Persistent copy of a ring: a file of raw records after a 16 byte header,
// appended to on every flush and read back into a fresh ring after boot.
#pragma once

#include "ring.h"

#include <QByteArray>
#include <QString>

namespace vigil {

class Store
{
public:
    Store(const QString &path, uint32_t recordSize, uint64_t keep);

    // Fills a freshly created ring with the newest records of the file.
    bool load(Ring *ring) const;
    // Appends the records the ring holds beyond ring->flushed().
    bool flush(Ring *ring) const;

private:
    QByteArray records(bool *clean) const;
    bool write(const QByteArray &data) const;
    bool compact() const;

    QString m_path;
    uint32_t m_recordSize;
    uint64_t m_keep;
};

} // namespace vigil
