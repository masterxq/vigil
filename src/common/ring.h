// SPDX-License-Identifier: GPL-2.0-or-later
// Ring buffer of fixed size records in a shared memory mapped file.
//
// Layout: a 64 byte RingHeader followed by `capacity` slots of `recordSize`
// bytes. Record n (counting from 0 since the ring was created) lives in slot
// n % capacity. The writer copies the record into its slot first and then
// advances `written` with release semantics; a reader loads `written` with
// acquire semantics, copies records and loads `written` again to drop those
// the writer may have overwritten meanwhile.
#pragma once

#include <QByteArray>
#include <QString>
#include <cstdint>

namespace vigil {

struct RingHeader {
    char magic[8];       // "VIGILRB1"
    uint32_t version;
    uint32_t recordSize;
    uint64_t capacity;
    uint64_t written;    // records appended since creation
    uint64_t flushed;    // records written to persistent storage (writer only)
    uint64_t reserved[3];
};
static_assert(sizeof(RingHeader) == 64, "RingHeader layout is part of the file format");

class Ring
{
public:
    Ring() = default;
    ~Ring();
    Ring(const Ring &) = delete;
    Ring &operator=(const Ring &) = delete;

    // Writer: map `path`, creating or reinitialising it unless it already
    // holds a ring with the same record size and capacity.
    bool create(const QString &path, uint32_t recordSize, uint64_t capacity);
    // Reader: map an existing ring read-only.
    bool openReadOnly(const QString &path);
    void close();

    bool isOpen() const { return m_header != nullptr; }
    bool reused() const { return m_reused; }
    uint32_t recordSize() const { return m_recordSize; }
    uint64_t capacity() const { return m_capacity; }
    uint64_t written() const;
    uint64_t flushed() const;
    void setFlushed(uint64_t n);
    // Index of the oldest record still held.
    uint64_t first() const;

    void append(const void *record);
    // Copies records [from, to) into `out`; returns the index of the first
    // record copied (records overwritten during the copy are dropped).
    uint64_t read(uint64_t from, uint64_t to, QByteArray *out) const;

private:
    RingHeader *m_header = nullptr;
    unsigned char *m_slots = nullptr;
    size_t m_mapSize = 0;
    uint32_t m_recordSize = 0;
    uint64_t m_capacity = 0;
    bool m_reused = false;
};

} // namespace vigil
