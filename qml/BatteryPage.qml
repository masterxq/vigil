// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Vigil
import "Fmt.js" as Fmt

Kirigami.ScrollablePage {
    id: page
    property bool appActive: true
    title: i18n("Battery")

    Binding { target: Battery; property: "active"; value: page.appActive && page.visible }

    readonly property var b: Battery.values
    // Averages over the last three hours of the recording, sleep included.
    readonly property var recent: {
        History.records // re-evaluate on new data
        var now = Date.now()
        return History.stats(now - 3 * 3600000, now)
    }
    readonly property var day: {
        History.records
        var now = Date.now()
        return History.stats(now - 24 * 3600000, now)
    }
    readonly property var all: {
        History.records
        return History.stats(History.first, History.last + 1)
    }

    function statusText(s) {
        switch (s) {
        case 1: return i18n("Charging")
        case 2: return i18n("Discharging")
        case 3: return i18n("Not charging")
        case 4: return i18n("Full")
        }
        return i18n("Unknown")
    }

    Kirigami.FormLayout {
        Kirigami.Separator { Kirigami.FormData.isSection: true; Kirigami.FormData.label: i18n("Now") }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Charge:")
            text: b.capacity !== undefined ? Fmt.percent(b.capacity) + " · " + Fmt.charge(b.chargeNowMah) + " · "
                                              + Fmt.energy(b.energyNowMwh) : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("State:")
            text: page.statusText(b.status) + (b.external ? " · " + i18n("cable") : "")
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Voltage:")
            text: b.voltageMv !== undefined ? Fmt.num(b.voltageMv / 1000, 3) + " V" : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Temperature:")
            text: b.tempC !== undefined ? Fmt.num(b.tempC, 1) + " °C" : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Time left:")
            readonly property real rate: page.recent.avgMa !== undefined ? -page.recent.avgMa : 0
            visible: b.status === 2
            text: rate > 1 && b.chargeNowMah !== undefined
                  ? i18n("%1 at %2 (average of the last 3 hours)", Fmt.duration(b.chargeNowMah / rate * 3600000),
                         Fmt.current(-rate))
                  : "–"
            wrapMode: Text.Wrap
            Layout.maximumWidth: Kirigami.Units.gridUnit * 16
        }

        Kirigami.Separator { Kirigami.FormData.isSection: true; Kirigami.FormData.label: i18n("Health") }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Full charge:")
            text: b.chargeFullMah !== undefined
                  ? Fmt.charge(b.chargeFullMah) + " · " + Fmt.energy(b.energyFullMwh) : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Design:")
            text: b.chargeFullDesignMah !== undefined
                  ? Fmt.charge(b.chargeFullDesignMah) + " · " + Fmt.energy(b.energyFullDesignMwh) : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Capacity left:")
            text: b.chargeFullMah && b.chargeFullDesignMah
                  ? Fmt.percent(100 * b.chargeFullMah / b.chargeFullDesignMah) : "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Cycles recorded:")
            text: b.chargeFullMah && page.all.chargeOut !== undefined
                  ? i18n("%1 (%2 drawn since %3)", Fmt.num(page.all.chargeOut / b.chargeFullMah, 2),
                         Fmt.charge(page.all.chargeOut), Fmt.time(History.first, true))
                  : "–"
            wrapMode: Text.Wrap
            Layout.maximumWidth: Kirigami.Units.gridUnit * 16
        }

        Kirigami.Separator { Kirigami.FormData.isSection: true; Kirigami.FormData.label: i18n("Last 24 hours") }
        QQC2.Label {
            Kirigami.FormData.label: i18n("In / out:")
            text: Fmt.charge(page.day.chargeIn) + " / " + Fmt.charge(page.day.chargeOut)
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Average:")
            text: Fmt.current(page.day.avgMa) + " · " + Fmt.power(page.day.avgMw)
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Display on:")
            text: Fmt.duration(page.day.displayMs) + " · " + Fmt.current(page.day.avgDisplayMa)
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Awake, display off:")
            text: Fmt.duration(page.day.awakeMs - page.day.displayMs) + " · " + Fmt.current(page.day.avgDarkMa)
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Asleep:")
            text: Fmt.duration(page.day.sleepMs) + " · " + Fmt.current(page.day.avgSleepMa)
        }

        Kirigami.Separator { Kirigami.FormData.isSection: true; Kirigami.FormData.label: i18n("Cell") }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Type:")
            text: [b.manufacturer, b.model, b.technology].filter(x => x).join(" · ") || "–"
        }
        QQC2.Label {
            Kirigami.FormData.label: i18n("Charge voltage:")
            text: b.chargeVoltageMv !== undefined ? Fmt.num(b.chargeVoltageMv / 1000, 2) + " V" : "–"
        }
    }
}
