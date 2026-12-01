// SPDX-License-Identifier: GPL-2.0-or-later
#include "sysfs.h"
#include "record.h"

#include <QDir>
#include <QFile>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

namespace vigil {

QByteArray sysfsRoot()
{
    return qgetenv("VIGIL_SYSFS_ROOT");
}

bool readText(const QByteArray &path, QByteArray *out)
{
    int fd = ::open(path.constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    char buf[256];
    ssize_t n;
    do {
        n = ::read(fd, buf, sizeof(buf) - 1);
    } while (n < 0 && errno == EINTR);
    ::close(fd);
    if (n < 0)
        return false;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == ' '))
        --n;
    *out = QByteArray(buf, n);
    return true;
}

bool readInt(const QByteArray &path, long long *out)
{
    QByteArray t;
    if (!readText(path, &t) || t.isEmpty())
        return false;
    bool ok = false;
    *out = t.toLongLong(&ok);
    return ok;
}

bool readDouble(const QByteArray &path, double *out)
{
    QByteArray t;
    if (!readText(path, &t) || t.isEmpty())
        return false;
    bool ok = false;
    *out = t.toDouble(&ok);
    return ok;
}

bool IioChannel::read(double *value) const
{
    long long r;
    if (!readInt(raw, &r))
        return false;
    *value = (double(r) + offset) * scale;
    return true;
}

static QStringList entries(const QByteArray &dir)
{
    return QDir(QString::fromLocal8Bit(dir)).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::System,
                                                       QDir::Name);
}

static bool exists(const QByteArray &path)
{
    return ::access(path.constData(), F_OK) == 0;
}

// The MT6360 ADC driver reports its scale in uV and uA per LSB, not in the
// mV and mA of the IIO ABI.
static IioChannel iioChannel(const QByteArray &dev, const char *base, double defaultScale)
{
    IioChannel c;
    c.raw = dev + '/' + base + "_raw";
    if (readDouble(dev + '/' + base + "_scale", &c.scale))
        c.scale /= 1000.0;
    else
        c.scale = defaultScale;
    if (!readDouble(dev + '/' + base + "_offset", &c.offset))
        c.offset = 0;
    return c;
}

void Sysfs::discover()
{
    const QByteArray root = sysfsRoot();
    m_battery.clear();
    m_external.clear();
    const QByteArray ps = root + "/sys/class/power_supply";
    for (const QString &e : entries(ps)) {
        const QByteArray d = ps + '/' + e.toLocal8Bit();
        QByteArray type;
        if (!readText(d + "/type", &type))
            continue;
        if (type == "Battery") {
            if (m_battery.isEmpty() && exists(d + "/charge_counter"))
                m_battery = d;
        } else if (exists(d + "/online")) {
            m_external.append(d + "/online");
        }
    }

    m_backlight.clear();
    m_maxBrightness = 0;
    const QByteArray bl = root + "/sys/class/backlight";
    for (const QString &e : entries(bl)) {
        const QByteArray d = bl + '/' + e.toLocal8Bit();
        if (readInt(d + "/max_brightness", &m_maxBrightness) && m_maxBrightness > 0) {
            m_backlight = d;
            break;
        }
    }
    m_dpms.clear();
    const QByteArray drm = root + "/sys/class/drm";
    for (const QString &e : entries(drm)) {
        const QByteArray d = drm + '/' + e.toLocal8Bit();
        QByteArray status;
        if (exists(d + "/dpms") && readText(d + "/status", &status) && status == "connected")
            m_dpms.append(d + "/dpms");
    }

    // MediaTek MT6360 charger ADC: VBUSDIV5 is in_voltage1, IBUS in_current5.
    m_haveAdc = false;
    const QByteArray iio = root + "/sys/bus/iio/devices";
    for (const QString &e : entries(iio)) {
        const QByteArray d = iio + '/' + e.toLocal8Bit();
        QByteArray name;
        if (!readText(d + "/name", &name) || !name.contains("mt6360"))
            continue;
        if (!exists(d + "/in_voltage1_raw") || !exists(d + "/in_current5_raw"))
            continue;
        m_vbus = iioChannel(d, "in_voltage1", 6.25);
        m_ibus = iioChannel(d, "in_current5", 2.5);
        m_haveAdc = true;
        break;
    }
    rescanWakeupSources();
}

void Sysfs::rescanWakeupSources()
{
    m_wakeup.clear();
    const QByteArray w = sysfsRoot() + "/sys/class/wakeup";
    for (const QString &e : entries(w)) {
        const QByteArray d = w + '/' + e.toLocal8Bit();
        // Only sources of devices: wakelocks without a device (e.g. those of
        // a Wi-Fi driver) count events around every suspend and resume.
        WakeupSource s;
        if (!exists(d + "/device") || !readText(d + "/name", &s.name))
            continue;
        s.countPath = d + "/event_count";
        m_wakeup.append(s);
    }
}

bool Sysfs::externalOnline() const
{
    for (const QByteArray &p : m_external) {
        long long v;
        if (readInt(p, &v) && v > 0)
            return true;
    }
    return false;
}

bool Sysfs::inputPower(int *mw) const
{
    if (!m_haveAdc)
        return false;
    double mv, ma;
    if (!m_vbus.read(&mv) || !m_ibus.read(&ma))
        return false;
    *mw = int(mv * ma / 1000.0);
    return true;
}

int Sysfs::brightness() const
{
    if (!m_dpms.isEmpty()) {
        bool on = false;
        for (const QByteArray &p : m_dpms) {
            QByteArray t;
            if (readText(p, &t) && t == "On")
                on = true;
        }
        if (!on)
            return 0;
    }
    if (m_backlight.isEmpty())
        return m_dpms.isEmpty() ? 0 : 1000;
    long long b, power = 0;
    if (!readInt(m_backlight + "/brightness", &b))
        return 0;
    if (readInt(m_backlight + "/bl_power", &power) && power != 0)
        return 0;
    if (b <= 0)
        return 0;
    return int(std::max(1LL, b * 1000 / m_maxBrightness));
}

uint8_t parseStatus(const QByteArray &text)
{
    if (text == "Charging")
        return StatusCharging;
    if (text == "Discharging")
        return StatusDischarging;
    if (text == "Not charging")
        return StatusNotCharging;
    if (text == "Full")
        return StatusFull;
    return StatusUnknown;
}

} // namespace vigil

namespace vigil {

QByteArray irqName(int irq)
{
    QFile f(QString::fromLocal8Bit(sysfsRoot() + "/proc/interrupts"));
    if (irq < 0 || !f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray prefix = QByteArray::number(irq) + ':';
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        const QByteArray l = line.trimmed();
        if (!l.startsWith(prefix))
            continue;
        const QList<QByteArray> fields = l.simplified().split(' ');
        return fields.isEmpty() ? QByteArray() : fields.last();
    }
    return {};
}

} // namespace vigil
