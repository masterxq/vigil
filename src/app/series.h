// SPDX-License-Identifier: GPL-2.0-or-later
// A time series of intervals with an average battery current each, the data
// a Chart draws. History builds it from the records of vigild, LiveSeries
// from current_now read once a second.
#pragma once

#include <QObject>
#include <QVariantMap>
#include <QVector>

namespace vigil {

struct Interval {
    enum Kind : uint8_t { Awake, Sleep, Gap };
    enum Flag : uint8_t { External = 1, Invalid = 2 };
    qint64 t0;          // ms since the epoch
    qint64 t1;
    qint64 durationMs;  // measured duration (boottime where possible)
    float ma;           // average battery current, positive into the battery
    float mw;           // average battery power
    int32_t dqUah;      // charge into the battery
    uint16_t brightness;
    uint8_t kind;
    uint8_t flags;
};

class Series : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double first READ first NOTIFY changed)
    Q_PROPERTY(double last READ last NOTIFY changed)
    Q_PROPERTY(bool empty READ empty NOTIFY changed)
public:
    using QObject::QObject;

    const QVector<Interval> &intervals() const { return m_iv; }
    double first() const { return m_iv.isEmpty() ? 0 : double(m_iv.first().t0); }
    double last() const { return m_iv.isEmpty() ? 0 : double(m_iv.last().t1); }
    bool empty() const { return m_iv.isEmpty(); }
    // Index of the first interval ending after t.
    int indexAfter(qint64 t) const;

    // Totals and averages over [from, to): chargeIn/chargeOut (mAh),
    // energyIn/energyOut (mWh), awakeMs, sleepMs, gapMs, displayMs, sleeps,
    // avgMa, avgMw, avgAwakeMa, avgSleepMa, avgDisplayMa, avgDarkMa
    // (awake with the display off), externalMs.
    Q_INVOKABLE QVariantMap stats(double from, double to) const;

Q_SIGNALS:
    void changed();

protected:
    QVector<Interval> m_iv;
};

} // namespace vigil
