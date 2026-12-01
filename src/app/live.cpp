// SPDX-License-Identifier: GPL-2.0-or-later
#include "live.h"
#include "record.h"

#include <QDateTime>

namespace vigil {

LiveSeries::LiveSeries(QObject *parent)
    : Series(parent)
{
    m_sysfs.discover();
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &LiveSeries::sample);
}

void LiveSeries::setActive(bool active)
{
    if (active == m_timer.isActive())
        return;
    if (active) {
        m_lastT = 0;
        sample();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    Q_EMIT activeChanged();
}

void LiveSeries::sample()
{
    long long ua, uv;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_valid = readInt(m_sysfs.batteryAttr("current_now"), &ua) && readInt(m_sysfs.batteryAttr("voltage_now"), &uv);
    m_external = m_sysfs.externalOnline();
    int mw;
    m_inputMw = m_external && m_sysfs.inputPower(&mw) ? mw : -1;
    if (m_valid) {
        m_ma = double(ua) / 1000.0;
        m_mv = double(uv) / 1000.0;
        m_mw = m_ma * m_mv / 1000.0;
        if (m_lastT > 0 && now > m_lastT && now - m_lastT < 5000) {
            Interval iv {};
            iv.t0 = m_lastT;
            iv.t1 = now;
            iv.durationMs = now - m_lastT;
            iv.ma = float(m_ma);
            iv.mw = float(m_mw);
            iv.dqUah = int32_t(m_ma * double(iv.durationMs) / 3600.0);
            iv.kind = Interval::Awake;
            iv.flags = m_external ? Interval::External : 0;
            iv.brightness = 1000;
            m_iv.append(iv);
            const qint64 keep = now - qint64(window()) * 1000;
            int drop = 0;
            while (drop < m_iv.size() && m_iv[drop].t1 < keep)
                ++drop;
            if (drop > 0)
                m_iv.remove(0, drop);
        }
        m_lastT = now;
    }
    Q_EMIT sampled();
    Q_EMIT changed();
}

BatteryInfo::BatteryInfo(QObject *parent)
    : QObject(parent)
{
    m_sysfs.discover();
    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &BatteryInfo::update);
    update();
}

void BatteryInfo::setActive(bool active)
{
    if (active == m_timer.isActive())
        return;
    if (active) {
        update();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    Q_EMIT activeChanged();
}

void BatteryInfo::update()
{
    QVariantMap m;
    auto num = [&](const char *attr, const char *key, double div) {
        long long v;
        if (readInt(m_sysfs.batteryAttr(attr), &v))
            m[QLatin1String(key)] = double(v) / div;
    };
    auto text = [&](const char *attr, const char *key) {
        QByteArray t;
        if (readText(m_sysfs.batteryAttr(attr), &t))
            m[QLatin1String(key)] = QString::fromUtf8(t);
    };
    num("capacity", "capacity", 1);
    num("voltage_now", "voltageMv", 1000);
    num("temp", "tempC", 10);
    num("charge_full", "chargeFullMah", 1000);
    num("charge_full_design", "chargeFullDesignMah", 1000);
    num("charge_now", "chargeNowMah", 1000);
    num("energy_now", "energyNowMwh", 1000);
    num("energy_full", "energyFullMwh", 1000);
    num("energy_full_design", "energyFullDesignMwh", 1000);
    num("constant_charge_voltage_max", "chargeVoltageMv", 1000);
    QByteArray status;
    if (readText(m_sysfs.batteryAttr("status"), &status))
        m[QStringLiteral("status")] = int(parseStatus(status));
    text("technology", "technology");
    text("model_name", "model");
    text("manufacturer", "manufacturer");
    m[QStringLiteral("external")] = m_sysfs.externalOnline();
    if (m != m_values) {
        m_values = m;
        Q_EMIT changed();
    }
}

} // namespace vigil
