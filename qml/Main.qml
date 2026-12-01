// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import org.kde.kirigami as Kirigami
import Vigil

Kirigami.ApplicationWindow {
    id: root
    title: "Vigil"
    width: Kirigami.Units.gridUnit * 24
    height: Kirigami.Units.gridUnit * 40

    readonly property bool appActive: Qt.application.state === Qt.ApplicationActive

    Binding { target: History; property: "active"; value: root.appActive }

    function show(component) {
        pageStack.clear()
        pageStack.push(component)
    }

    globalDrawer: Kirigami.GlobalDrawer {
        title: "Vigil"
        titleIcon: "io.github.masterxq.Vigil"
        isMenu: !Kirigami.Settings.isMobile
        actions: [
            Kirigami.Action {
                text: i18n("Current")
                icon.name: "battery-profile-performance"
                onTriggered: root.show(currentPage)
            },
            Kirigami.Action {
                text: i18n("Battery")
                icon.name: "battery-good"
                onTriggered: root.show(batteryPage)
            },
            Kirigami.Action {
                text: i18n("Sleep")
                icon.name: "system-suspend"
                onTriggered: root.show(sleepPage)
            }
        ]
    }

    Component { id: currentPage; CurrentPage { appActive: root.appActive } }
    Component { id: batteryPage; BatteryPage { appActive: root.appActive } }
    Component { id: sleepPage; SleepPage { } }

    pageStack.initialPage: currentPage
    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar
}
