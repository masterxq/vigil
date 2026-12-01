// SPDX-License-Identifier: GPL-2.0-or-later
// vigild: records the battery charge counter into a ring buffer in memory
// (/run/vigil) and appends it to /var/lib/vigil once a day and on stop.
#include "sampler.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSocketNotifier>
#include <csignal>
#include <sys/signalfd.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("vigild"));
    app.setApplicationVersion(QStringLiteral(VIGIL_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Records the battery history for Vigil."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption interval(QStringLiteral("interval"), QStringLiteral("Seconds between samples while awake."),
                                QStringLiteral("s"), QStringLiteral("10"));
    QCommandLineOption days(QStringLiteral("days"), QStringLiteral("Days of samples kept at that interval."),
                            QStringLiteral("n"), QStringLiteral("30"));
    QCommandLineOption flush(QStringLiteral("flush-hours"),
                             QStringLiteral("Hours between writes to persistent storage."), QStringLiteral("h"),
                             QStringLiteral("24"));
    QCommandLineOption runDir(QStringLiteral("run-dir"), QStringLiteral("Directory of the ring buffers."),
                              QStringLiteral("dir"), QString::fromLatin1(vigil::kRunDir));
    QCommandLineOption stateDir(QStringLiteral("state-dir"), QStringLiteral("Directory of the persistent copy."),
                                QStringLiteral("dir"), QString::fromLatin1(vigil::kStateDir));
    parser.addOptions({interval, days, flush, runDir, stateDir});
    parser.process(app);

    vigil::Sampler::Options opt;
    opt.intervalMs = std::max(1, parser.value(interval).toInt()) * 1000;
    const uint64_t perDay = uint64_t(86400000 / opt.intervalMs);
    opt.capacity = std::max<uint64_t>(1024, perDay * uint64_t(std::max(1, parser.value(days).toInt())));
    opt.flushIntervalMs = qint64(std::max(1, parser.value(flush).toInt())) * 3600 * 1000;
    opt.runDir = parser.value(runDir);
    opt.stateDir = parser.value(stateDir);

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGINT);
    sigprocmask(SIG_BLOCK, &mask, nullptr);
    const int sfd = signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);

    vigil::Sampler sampler(opt);
    if (!sampler.start())
        return 1;

    QSocketNotifier notifier(sfd, QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, &app, [&] {
        signalfd_siginfo info;
        while (read(sfd, &info, sizeof(info)) == sizeof(info)) {
        }
        sampler.stop();
        app.quit();
    });
    return app.exec();
}
