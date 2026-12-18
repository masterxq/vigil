// SPDX-License-Identifier: GPL-2.0-or-later
#include "history.h"

#include <QDateTime>

#include <QDir>
#include <cmath>

namespace vigil {

History::History(QObject *parent)
    : Series(parent)
{
    m_runDir = qEnvironmentVariable("VIGIL_RUN_DIR", QString::fromLatin1(kRunDir));
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &History::update);
    update();
}

void History::setActive(bool active)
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

void History::update()
{
    const bool wasOpen = m_battery.isOpen();
    if (!m_battery.isOpen())
        m_battery.openReadOnly(m_runDir + QLatin1Char('/') + QLatin1String(kBatteryRing));
    if (!m_wake.isOpen())
        m_wake.openReadOnly(m_runDir + QLatin1Char('/') + QLatin1String(kWakeRing));
    if (m_battery.isOpen() != wasOpen)
        Q_EMIT availableChanged();
    if (!m_battery.isOpen())
        return;

    bool grew = false;
    if (m_wake.isOpen() && m_wake.written() > m_nextWake) {
        QByteArray data;
        const uint64_t to = m_wake.written();
        m_wake.read(m_nextWake, to, &data);
        m_nextWake = to;
        const auto *w = reinterpret_cast<const WakeRecord *>(data.constData());
        for (qsizetype i = 0; i < data.size() / qsizetype(sizeof(WakeRecord)); ++i)
            m_wakes.append(w[i]);
        grew = true;
    }

    const uint64_t to = m_battery.written();
    if (to < m_next) {
        // The ring was created anew.
        m_iv.clear();
        m_wakes.clear();
        m_next = 0;
        m_nextWake = 0;
        m_records = 0;
        m_havePrev = false;
    }
    if (to > m_next) {
        QByteArray data;
        const uint64_t start = m_battery.read(m_next, to, &data);
        if (start != m_next)
            m_havePrev = false;
        m_next = to;
        const auto *r = reinterpret_cast<const Record *>(data.constData());
        for (qsizetype i = 0; i < data.size() / qsizetype(sizeof(Record)); ++i)
            append(r[i]);
        grew = true;
    }
    if (grew)
        Q_EMIT changed();
}

void History::append(const Record &b)
{
    ++m_records;
    // A record from the future (a damaged file) would hide everything after it.
    if (b.realtimeMs <= 0 || b.realtimeMs > QDateTime::currentMSecsSinceEpoch() + 86400000) {
        m_havePrev = false;
        return;
    }
    if (!m_havePrev) {
        m_prev = b;
        m_havePrev = true;
        return;
    }
    const Record &a = m_prev;
    Interval iv {};
    iv.t0 = a.realtimeMs;
    iv.t1 = std::max(b.realtimeMs, a.realtimeMs + 1);
    const bool restart = (b.flags & FlagStart) || (a.flags & FlagStop) || b.boottimeMs <= a.boottimeMs;
    iv.durationMs = restart ? b.realtimeMs - a.realtimeMs : b.boottimeMs - a.boottimeMs;
    if ((a.flags & FlagSuspend) && (b.flags & FlagResume))
        iv.kind = Interval::Sleep;
    else if (restart)
        iv.kind = Interval::Gap;
    else
        iv.kind = Interval::Awake;
    if ((a.flags | b.flags) & FlagExternal)
        iv.flags |= Interval::External;
    iv.brightness = iv.kind == Interval::Awake ? a.brightness : 0;
    iv.dqUah = b.chargeUah - a.chargeUah;
    if (iv.durationMs > 0) {
        iv.ma = float(double(iv.dqUah) * 3600.0 / double(iv.durationMs));
        iv.mw = float(double(iv.ma) * (double(a.voltageMv) + double(b.voltageMv)) / 2000.0);
    }
    // A counter that jumped (reset by the bootloader) gives no average.
    if (((a.flags | b.flags) & FlagInvalid) || iv.durationMs <= 0 || std::fabs(iv.ma) > 20000.0f) {
        iv.flags |= Interval::Invalid;
        iv.ma = iv.mw = NAN;
        iv.dqUah = 0;
    }
    if (!m_iv.isEmpty() && iv.t0 < m_iv.last().t1)
        iv.t0 = m_iv.last().t1;
    if (iv.t1 > iv.t0)
        m_iv.append(iv);
    m_prev = b;
}

QVariantList History::sleeps(int max) const
{
    QVariantList list;
    int w = int(m_wakes.size()) - 1;
    for (int i = int(m_iv.size()) - 1; i >= 0 && list.size() < max; --i) {
        const Interval &iv = m_iv[i];
        if (iv.kind != Interval::Sleep)
            continue;
        QVariantMap m;
        m[QStringLiteral("start")] = double(iv.t0);
        m[QStringLiteral("end")] = double(iv.t1);
        m[QStringLiteral("durationMs")] = double(iv.durationMs);
        m[QStringLiteral("ma")] = (iv.flags & Interval::Invalid) ? QVariant() : QVariant(iv.ma);
        m[QStringLiteral("mw")] = (iv.flags & Interval::Invalid) ? QVariant() : QVariant(iv.mw);
        while (w >= 0 && m_wakes[w].realtimeMs > iv.t1)
            --w;
        if (w >= 0 && m_wakes[w].realtimeMs == iv.t1) {
            m[QStringLiteral("sources")] = QString::fromLatin1(m_wakes[w].sources,
                                                               qstrnlen(m_wakes[w].sources, sizeof(m_wakes[w].sources)));
            m[QStringLiteral("irq")] = m_wakes[w].wakeupIrq;
        }
        list.append(m);
    }
    return list;
}

} // namespace vigil
