// SPDX-License-Identifier: GPL-2.0-or-later
#include "series.h"

#include <algorithm>
#include <cmath>

namespace vigil {

int Series::indexAfter(qint64 t) const
{
    auto it = std::upper_bound(m_iv.cbegin(), m_iv.cend(), t,
                               [](qint64 v, const Interval &i) { return v < i.t1; });
    return int(it - m_iv.cbegin());
}

QVariantMap Series::stats(double fromD, double toD) const
{
    const qint64 from = qint64(fromD), to = qint64(toD);
    double in = 0, out = 0, ein = 0, eout = 0;
    double ms[3] = {0, 0, 0}, q[3] = {0, 0, 0};
    double displayMs = 0, displayQ = 0, darkMs = 0, darkQ = 0, externalMs = 0, e = 0;
    int sleeps = 0;
    for (int i = indexAfter(from); i < m_iv.size() && m_iv[i].t0 < to; ++i) {
        const Interval &iv = m_iv[i];
        const qint64 span = iv.t1 - iv.t0;
        const qint64 ov = std::min(iv.t1, to) - std::max(iv.t0, from);
        if (span <= 0 || ov <= 0)
            continue;
        if (iv.kind == Interval::Sleep && iv.t1 <= to)
            ++sleeps;
        if (iv.flags & Interval::Invalid)
            continue;
        const double f = double(ov) / double(span);
        const double dq = iv.dqUah * f / 1000.0;               // mAh
        const double de = double(iv.mw) * double(ov) / 3.6e6;  // mWh
        (dq > 0 ? in : out) += dq;
        (de > 0 ? ein : eout) += de;
        e += de;
        const double d = double(iv.durationMs) * f;
        ms[iv.kind] += d;
        q[iv.kind] += dq;
        if (iv.flags & Interval::External)
            externalMs += d;
        if (iv.kind == Interval::Awake) {
            if (iv.brightness > 0) {
                displayMs += d;
                displayQ += dq;
            } else {
                darkMs += d;
                darkQ += dq;
            }
        }
    }
    auto avg = [](double mah, double t) { return t > 0 ? QVariant(mah * 3.6e6 / t) : QVariant(); };
    const double total = ms[0] + ms[1] + ms[2];
    QVariantMap m;
    m[QStringLiteral("chargeIn")] = in;
    m[QStringLiteral("chargeOut")] = -out;
    m[QStringLiteral("energyIn")] = ein;
    m[QStringLiteral("energyOut")] = -eout;
    m[QStringLiteral("awakeMs")] = ms[Interval::Awake];
    m[QStringLiteral("sleepMs")] = ms[Interval::Sleep];
    m[QStringLiteral("gapMs")] = ms[Interval::Gap];
    m[QStringLiteral("displayMs")] = displayMs;
    m[QStringLiteral("externalMs")] = externalMs;
    m[QStringLiteral("sleeps")] = sleeps;
    m[QStringLiteral("avgMa")] = avg(in + out, total);
    m[QStringLiteral("avgMw")] = total > 0 ? QVariant(e * 3.6e6 / total) : QVariant();
    m[QStringLiteral("avgAwakeMa")] = avg(q[Interval::Awake], ms[Interval::Awake]);
    m[QStringLiteral("avgSleepMa")] = avg(q[Interval::Sleep], ms[Interval::Sleep]);
    m[QStringLiteral("avgDisplayMa")] = avg(displayQ, displayMs);
    m[QStringLiteral("avgDarkMa")] = avg(darkQ, darkMs);
    return m;
}

} // namespace vigil
