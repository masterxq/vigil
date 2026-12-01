// SPDX-License-Identifier: GPL-2.0-or-later
// Discovery and reading of the sysfs attributes vigil uses. All paths are
// below an optional root (environment variable VIGIL_SYSFS_ROOT) so that a
// copy of sysfs can stand in for the real one.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <cstdint>

namespace vigil {

QByteArray sysfsRoot();
bool readText(const QByteArray &path, QByteArray *out);
bool readInt(const QByteArray &path, long long *out);
bool readDouble(const QByteArray &path, double *out);

struct IioChannel {
    QByteArray raw;
    double scale = 1.0;
    double offset = 0.0;
    bool read(double *value) const;
};

class Sysfs
{
public:
    // Looks up the battery, external supplies, display and charger ADC.
    void discover();

    bool hasBattery() const { return !m_battery.isEmpty(); }
    QByteArray battery() const { return m_battery; }
    QByteArray batteryAttr(const char *name) const { return m_battery + '/' + name; }

    bool externalOnline() const;
    // Power drawn from the external supply in mW, from the charger ADC.
    bool inputPower(int *mw) const;
    // Display brightness in permille, 0 when no connector is on.
    int brightness() const;

    struct WakeupSource {
        QByteArray name;
        QByteArray countPath;
    };
    const QList<WakeupSource> &wakeupSources() const { return m_wakeup; }
    void rescanWakeupSources();

private:
    QByteArray m_battery;
    QList<QByteArray> m_external;
    QByteArray m_backlight;
    long long m_maxBrightness = 0;
    QList<QByteArray> m_dpms;
    bool m_haveAdc = false;
    IioChannel m_vbus;
    IioChannel m_ibus;
    QList<WakeupSource> m_wakeup;
};

uint8_t parseStatus(const QByteArray &text);
// Name of the handler of an interrupt in /proc/interrupts.
QByteArray irqName(int irq);

} // namespace vigil
