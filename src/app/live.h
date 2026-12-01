// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "series.h"
#include "sysfs.h"

#include <QElapsedTimer>
#include <QTimer>

namespace vigil {

// current_now of the battery, read once a second while active; the last
// `window` seconds are kept as a series for a chart.
class LiveSeries : public Series
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY sampled)
    Q_PROPERTY(double currentMa READ currentMa NOTIFY sampled)
    Q_PROPERTY(double powerMw READ powerMw NOTIFY sampled)
    Q_PROPERTY(double voltageMv READ voltageMv NOTIFY sampled)
    Q_PROPERTY(bool external READ external NOTIFY sampled)
    Q_PROPERTY(double inputMw READ inputMw NOTIFY sampled)
    Q_PROPERTY(int window READ window CONSTANT)
public:
    explicit LiveSeries(QObject *parent = nullptr);

    bool active() const { return m_timer.isActive(); }
    void setActive(bool active);
    bool valid() const { return m_valid; }
    double currentMa() const { return m_ma; }
    double powerMw() const { return m_mw; }
    double voltageMv() const { return m_mv; }
    bool external() const { return m_external; }
    double inputMw() const { return m_inputMw; }
    int window() const { return 600; }

Q_SIGNALS:
    void activeChanged();
    void sampled();

private:
    void sample();

    Sysfs m_sysfs;
    QTimer m_timer;
    qint64 m_lastT = 0;
    bool m_valid = false;
    double m_ma = 0, m_mw = 0, m_mv = 0, m_inputMw = -1;
    bool m_external = false;
};

// Static and slowly changing battery data straight from sysfs.
class BatteryInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
public:
    explicit BatteryInfo(QObject *parent = nullptr);
    bool active() const { return m_timer.isActive(); }
    void setActive(bool active);
    // capacity, status, voltageMv, tempC, chargeFullMah, chargeFullDesignMah,
    // chargeNowMah, energyNowMwh, energyFullMwh, energyFullDesignMwh,
    // technology, model, manufacturer
    QVariantMap values() const { return m_values; }

Q_SIGNALS:
    void activeChanged();
    void changed();

private:
    void update();
    Sysfs m_sysfs;
    QTimer m_timer;
    QVariantMap m_values;
};

} // namespace vigil
