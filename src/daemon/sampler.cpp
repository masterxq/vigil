// SPDX-License-Identifier: GPL-2.0-or-later
#include "sampler.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <algorithm>
#include <cstring>
#include <ctime>

namespace vigil {

namespace {

int64_t clockMs(clockid_t id)
{
    timespec ts {};
    clock_gettime(id, &ts);
    return int64_t(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

const char *kLogin1 = "org.freedesktop.login1";
const char *kLogin1Path = "/org/freedesktop/login1";
const char *kLogin1Manager = "org.freedesktop.login1.Manager";

} // namespace

Sampler::Sampler(const Options &options, QObject *parent)
    : QObject(parent)
    , m_opt(options)
    , m_batteryStore(options.stateDir + QLatin1Char('/') + QLatin1String(kBatteryLog), sizeof(Record),
                     options.capacity)
    , m_wakeStore(options.stateDir + QLatin1Char('/') + QLatin1String(kWakeLog), sizeof(WakeRecord),
                  options.wakeCapacity)
{
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Sampler::onTimer);
}

bool Sampler::start()
{
    m_sysfs.discover();
    if (!m_sysfs.hasBattery())
        qWarning("no battery with a charge counter found");

    QDir().mkpath(m_opt.runDir);
    QDir().mkpath(m_opt.stateDir);
    const QString battery = m_opt.runDir + QLatin1Char('/') + QLatin1String(kBatteryRing);
    const QString wake = m_opt.runDir + QLatin1Char('/') + QLatin1String(kWakeRing);
    if (!m_battery.create(battery, sizeof(Record), m_opt.capacity)) {
        qCritical("cannot create %s", qPrintable(battery));
        return false;
    }
    if (!m_wake.create(wake, sizeof(WakeRecord), m_opt.wakeCapacity)) {
        qCritical("cannot create %s", qPrintable(wake));
        return false;
    }
    if (!m_battery.reused())
        m_batteryStore.load(&m_battery);
    if (!m_wake.reused())
        m_wakeStore.load(&m_wake);
    m_lastFlushBoottime = clockMs(CLOCK_BOOTTIME);

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.connect(QLatin1String(kLogin1), QLatin1String(kLogin1Path), QLatin1String(kLogin1Manager),
                     QStringLiteral("PrepareForSleep"), this, SLOT(onPrepareForSleep(bool))))
        qWarning("cannot follow system sleep: %s", qPrintable(bus.lastError().message()));
    takeInhibitor();

    sample(FlagStart);
    m_timer.start(m_opt.intervalMs);
    return true;
}

void Sampler::stop()
{
    m_timer.stop();
    sample(FlagStop);
    flush();
}

void Sampler::takeInhibitor()
{
    if (m_inhibitor.isValid())
        return;
    QDBusMessage call = QDBusMessage::createMethodCall(QLatin1String(kLogin1), QLatin1String(kLogin1Path),
                                                       QLatin1String(kLogin1Manager), QStringLiteral("Inhibit"));
    call << QStringLiteral("sleep") << QStringLiteral("Vigil") << QStringLiteral("Recording the battery counter")
         << QStringLiteral("delay");
    QDBusReply<QDBusUnixFileDescriptor> reply = QDBusConnection::systemBus().call(call, QDBus::Block, 5000);
    if (reply.isValid())
        m_inhibitor = reply.value();
    else
        qWarning("no sleep delay lock: %s", qPrintable(reply.error().message()));
}

void Sampler::onTimer()
{
    sample(0);
}

void Sampler::onPrepareForSleep(bool start)
{
    if (start) {
        m_timer.stop();
        m_countsBeforeSleep = wakeupCounts();
        sample(FlagSuspend);
        m_suspendBoottime = clockMs(CLOCK_BOOTTIME);
        m_inhibitor = QDBusUnixFileDescriptor(); // releases the delay lock
        return;
    }
    sample(FlagResume);
    m_timer.start(m_opt.intervalMs);
    takeInhibitor();
}

QHash<QByteArray, long long> Sampler::wakeupCounts() const
{
    QHash<QByteArray, long long> counts;
    for (const Sysfs::WakeupSource &s : m_sysfs.wakeupSources()) {
        long long c;
        if (readInt(s.countPath, &c))
            counts.insert(s.name, c);
    }
    return counts;
}

void Sampler::sample(uint16_t flags)
{
    Record r {};
    r.realtimeMs = clockMs(CLOCK_REALTIME);
    r.boottimeMs = clockMs(CLOCK_BOOTTIME);
    long long v;
    if (readInt(m_sysfs.batteryAttr("charge_counter"), &v))
        r.chargeUah = int32_t(v);
    else
        flags |= FlagInvalid;
    if (readInt(m_sysfs.batteryAttr("current_now"), &v))
        r.currentUa = int32_t(v);
    if (readInt(m_sysfs.batteryAttr("voltage_now"), &v))
        r.voltageMv = uint16_t(std::clamp(v / 1000, 0LL, 65535LL));
    if (readInt(m_sysfs.batteryAttr("temp"), &v))
        r.tempDeciC = int16_t(std::clamp(v, -32768LL, 32767LL));
    if (readInt(m_sysfs.batteryAttr("capacity"), &v))
        r.capacity = uint8_t(std::clamp(v, 0LL, 100LL));
    QByteArray status;
    if (readText(m_sysfs.batteryAttr("status"), &status))
        r.status = parseStatus(status);
    if (m_sysfs.externalOnline()) {
        flags |= FlagExternal;
        int mw;
        if (m_sysfs.inputPower(&mw))
            r.inputMw = mw;
    }
    r.brightness = uint16_t(m_sysfs.brightness());
    r.flags = flags;
    m_battery.append(&r);

    if ((flags & FlagResume) && m_suspendBoottime >= 0) {
        WakeRecord w {};
        w.realtimeMs = r.realtimeMs;
        w.boottimeMs = r.boottimeMs;
        w.asleepMs = r.boottimeMs - m_suspendBoottime;
        long long irq;
        w.wakeupIrq = readInt(sysfsRoot() + "/sys/power/pm_wakeup_irq", &irq) ? int32_t(irq) : -1;
        const QHash<QByteArray, long long> after = wakeupCounts();
        QList<QPair<long long, QByteArray>> rose;
        for (auto it = after.cbegin(); it != after.cend(); ++it) {
            const long long d = it.value() - m_countsBeforeSleep.value(it.key(), it.value());
            if (d > 0)
                rose.append({d, it.key()});
        }
        std::sort(rose.begin(), rose.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        QByteArray names = irqName(w.wakeupIrq);
        for (const auto &p : rose) {
            if (!names.isEmpty())
                names += ',';
            names += p.second;
        }
        strncpy(w.sources, names.constData(), sizeof(w.sources) - 1);
        m_wake.append(&w);
        m_suspendBoottime = -1;
        // Wakeup sources come and go with drivers.
        m_sysfs.rescanWakeupSources();
    }

    if (r.boottimeMs - m_lastFlushBoottime >= m_opt.flushIntervalMs)
        flush();
}

void Sampler::flush()
{
    if (!m_batteryStore.flush(&m_battery))
        qWarning("cannot write the battery history");
    if (!m_wakeStore.flush(&m_wake))
        qWarning("cannot write the wake history");
    m_lastFlushBoottime = clockMs(CLOCK_BOOTTIME);
}

} // namespace vigil
