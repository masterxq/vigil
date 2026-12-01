// SPDX-License-Identifier: GPL-2.0-or-later
#include "chart.h"
#include "history.h"
#include "live.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QUrl>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("vigil");
    app.setApplicationName(QStringLiteral("vigil"));
    app.setApplicationDisplayName(QStringLiteral("Vigil"));
    app.setApplicationVersion(QStringLiteral(VIGIL_VERSION));
    app.setDesktopFileName(QStringLiteral("io.github.masterxq.Vigil"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("io.github.masterxq.Vigil")));

    qmlRegisterUncreatableType<vigil::Series>("Vigil", 1, 0, "Series", QStringLiteral("abstract"));
    qmlRegisterType<vigil::Chart>("Vigil", 1, 0, "Chart");
    vigil::History history;
    vigil::LiveSeries live;
    vigil::BatteryInfo battery;
    qmlRegisterSingletonInstance("Vigil", 1, 0, "History", &history);
    qmlRegisterSingletonInstance("Vigil", 1, 0, "Live", &live);
    qmlRegisterSingletonInstance("Vigil", 1, 0, "Battery", &battery);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
