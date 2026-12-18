// SPDX-License-Identifier: GPL-2.0-or-later
// Ring buffer, persistent store and interval computation.
#include "history.h"
#include "record.h"
#include "ring.h"
#include "store.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace vigil;

static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);                            \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static bool near(double a, double b, double tol)
{
    return std::fabs(a - b) <= tol;
}

static Record rec(int64_t t, int32_t q, uint16_t flags = 0, uint16_t brightness = 0)
{
    Record r {};
    r.realtimeMs = 1700000000000LL + t;
    r.boottimeMs = 5000 + t;
    r.chargeUah = q;
    r.voltageMv = 4000;
    r.brightness = brightness;
    r.flags = flags;
    return r;
}

static void testRing(const QString &dir)
{
    Ring w;
    CHECK(w.create(dir + QStringLiteral("/r.ring"), sizeof(Record), 8));
    CHECK(!w.reused());
    for (int i = 0; i < 20; ++i) {
        Record r = rec(i * 1000, i);
        w.append(&r);
    }
    CHECK(w.written() == 20);
    CHECK(w.first() == 12);
    Ring r;
    CHECK(r.openReadOnly(dir + QStringLiteral("/r.ring")));
    QByteArray data;
    const uint64_t start = r.read(0, 20, &data);
    // The slot of the next record counts as being overwritten.
    CHECK(start == 13);
    CHECK(data.size() == 7 * qsizetype(sizeof(Record)));
    CHECK(reinterpret_cast<const Record *>(data.constData())[0].chargeUah == 13);

    Ring again;
    CHECK(again.create(dir + QStringLiteral("/r.ring"), sizeof(Record), 8));
    CHECK(again.reused());
    CHECK(again.written() == 20);
    Ring other;
    CHECK(other.create(dir + QStringLiteral("/r.ring"), sizeof(Record), 16));
    CHECK(!other.reused());
    CHECK(other.written() == 0);
}

static void testStore(const QString &dir)
{
    Store store(dir + QStringLiteral("/s.log"), sizeof(Record), 6);
    Ring a;
    CHECK(a.create(dir + QStringLiteral("/a.ring"), sizeof(Record), 6));
    for (int i = 0; i < 4; ++i) {
        Record r = rec(i * 1000, i);
        a.append(&r);
    }
    CHECK(store.flush(&a));
    CHECK(a.flushed() == 4);
    for (int i = 4; i < 15; ++i) {
        Record r = rec(i * 1000, i);
        a.append(&r);
        if (i % 3 == 0)
            CHECK(store.flush(&a));
    }
    CHECK(store.flush(&a));
    Ring b;
    CHECK(b.create(dir + QStringLiteral("/b.ring"), sizeof(Record), 6));
    CHECK(store.load(&b));
    CHECK(b.written() == 6);
    CHECK(b.flushed() == 6);
    QByteArray data;
    // A full ring hides its oldest record from readers (its slot is next).
    const uint64_t start = b.read(0, 6, &data);
    const auto *r = reinterpret_cast<const Record *>(data.constData());
    CHECK(start == 1);
    CHECK(data.size() == 5 * qsizetype(sizeof(Record)));
    if (data.size() == 5 * qsizetype(sizeof(Record))) {
        for (int i = 0; i < 5; ++i)
            CHECK(r[i].chargeUah == 10 + i);
    }
}

// Two store files joined (a restored state directory): the second header starts a new run of records.
static void testJoinedStore(const QString &dir)
{
    const QString path = dir + QStringLiteral("/j.log");
    Store store(path, sizeof(Record), 100);
    Ring a;
    CHECK(a.create(dir + QStringLiteral("/ja.ring"), sizeof(Record), 100));
    for (int i = 0; i < 3; ++i) {
        Record r = rec(i * 1000, i);
        a.append(&r);
    }
    CHECK(store.flush(&a));
    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const QByteArray one = f.readAll();
    f.close();
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Append));
    f.write(one);
    f.close();
    Ring b;
    CHECK(b.create(dir + QStringLiteral("/jb.ring"), sizeof(Record), 100));
    CHECK(store.load(&b));
    CHECK(b.written() == 6);
    QByteArray data;
    b.read(0, 6, &data);
    const auto *r = reinterpret_cast<const Record *>(data.constData());
    CHECK(data.size() == 6 * qsizetype(sizeof(Record)));
    CHECK(r[2].chargeUah == 2 && r[3].chargeUah == 0 && r[5].chargeUah == 2);
    // the file was written anew: one header, six records
    CHECK(QFileInfo(path).size() == one.size() + 3 * qint64(sizeof(Record)));
}

static void testHistory(const QString &dir)
{
    qputenv("VIGIL_RUN_DIR", dir.toLocal8Bit());
    Ring w;
    CHECK(w.create(dir + QLatin1Char('/') + QLatin1String(kBatteryRing), sizeof(Record), 64));
    const Record rs[] = {
        rec(0, 100000, FlagStart, 500),
        rec(10000, 99000, 0, 500),         // 10 s, -1000 uAh: -360 mA
        rec(20000, 98500, FlagSuspend, 0), // 10 s, -500 uAh: -180 mA
        rec(3620000, 86500, FlagResume),   // 1 h asleep, -12000 uAh: -12 mA
        rec(3630000, 86400, FlagStop),
        rec(7230000, 80400, FlagStart),    // off for 1 h, -6 mA
    };
    for (const Record &r : rs)
        w.append(&r);
    History h;
    CHECK(h.available());
    const QVector<Interval> &iv = h.intervals();
    CHECK(iv.size() == 5);
    if (iv.size() == 5) {
        CHECK(iv[0].kind == Interval::Awake && near(iv[0].ma, -360, 0.01) && iv[0].brightness == 500);
        CHECK(iv[1].kind == Interval::Awake && near(iv[1].ma, -180, 0.01));
        CHECK(iv[2].kind == Interval::Sleep && near(iv[2].ma, -12, 0.001));
        CHECK(iv[3].kind == Interval::Awake && near(iv[3].ma, -36, 0.01));
        CHECK(iv[4].kind == Interval::Gap && near(iv[4].ma, -6, 0.001));
        CHECK(near(iv[2].mw, -48, 0.01));
    }
    const QVariantMap s = h.stats(h.first(), h.last());
    CHECK(near(s.value(QStringLiteral("chargeOut")).toDouble(), 19.6, 1e-6));
    CHECK(near(s.value(QStringLiteral("chargeIn")).toDouble(), 0, 1e-9));
    CHECK(s.value(QStringLiteral("sleeps")).toInt() == 1);
    CHECK(near(s.value(QStringLiteral("avgSleepMa")).toDouble(), -12, 1e-6));
    CHECK(near(s.value(QStringLiteral("displayMs")).toDouble(), 20000, 1e-6));
    CHECK(near(s.value(QStringLiteral("avgDisplayMa")).toDouble(), -270, 1e-6));
    // Half of the sleep interval.
    const double mid = double(iv[2].t0 + iv[2].t1) / 2;
    const QVariantMap half = h.stats(mid, double(iv[2].t1));
    CHECK(near(half.value(QStringLiteral("chargeOut")).toDouble(), 6, 1e-6));

    // New records are picked up.
    Record r = rec(7240000, 80300);
    w.append(&r);
    h.update();
    CHECK(h.intervals().size() == 6);
    const QVariantList sl = h.sleeps(10);
    CHECK(sl.size() == 1);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    testRing(dir.path());
    testStore(dir.path());
    testJoinedStore(dir.path());
    testHistory(dir.path());
    if (failures)
        std::fprintf(stderr, "%d checks failed\n", failures);
    else
        std::printf("all checks passed\n");
    return failures ? 1 : 0;
}
