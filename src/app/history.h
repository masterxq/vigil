// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "record.h"
#include "ring.h"
#include "series.h"

#include <QTimer>
#include <QVariantList>

namespace vigil {

// The recorded battery history: the ring buffers of vigild, read-only.
class History : public Series
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(int records READ records NOTIFY changed)
public:
    explicit History(QObject *parent = nullptr);

    bool available() const { return m_battery.isOpen(); }
    bool active() const { return m_timer.isActive(); }
    void setActive(bool active);
    int records() const { return int(m_records); }

    // Newest sleeps first: start, end, durationMs, ma, mw, sources, irq.
    Q_INVOKABLE QVariantList sleeps(int max) const;

public Q_SLOTS:
    void update();

Q_SIGNALS:
    void availableChanged();
    void activeChanged();

private:
    void append(const Record &r);

    QString m_runDir;
    Ring m_battery;
    Ring m_wake;
    uint64_t m_next = 0;
    uint64_t m_nextWake = 0;
    uint64_t m_records = 0;
    bool m_havePrev = false;
    Record m_prev {};
    QVector<WakeRecord> m_wakes;
    QTimer m_timer;
};

} // namespace vigil
