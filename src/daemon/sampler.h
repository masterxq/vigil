// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "record.h"
#include "ring.h"
#include "store.h"
#include "sysfs.h"

#include <QDBusUnixFileDescriptor>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace vigil {

class Sampler : public QObject
{
    Q_OBJECT
public:
    struct Options {
        QString runDir;
        QString stateDir;
        int intervalMs = 10000;
        uint64_t capacity = 1 << 18;
        uint64_t wakeCapacity = 1 << 14;
        qint64 flushIntervalMs = 24LL * 3600 * 1000;
    };

    explicit Sampler(const Options &options, QObject *parent = nullptr);
    bool start();
    // Takes the last sample and writes everything to persistent storage.
    void stop();

private Q_SLOTS:
    void onTimer();
    void onPrepareForSleep(bool start);

private:
    void sample(uint16_t flags);
    void takeInhibitor();
    QHash<QByteArray, long long> wakeupCounts() const;
    void flush();

    Options m_opt;
    Sysfs m_sysfs;
    Ring m_battery;
    Ring m_wake;
    Store m_batteryStore;
    Store m_wakeStore;
    QTimer m_timer;
    QDBusUnixFileDescriptor m_inhibitor;
    QHash<QByteArray, long long> m_countsBeforeSleep;
    int64_t m_suspendBoottime = -1;
    int64_t m_lastFlushBoottime = 0;
    bool m_first = true;
};

} // namespace vigil
