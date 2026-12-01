// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Vigil
import "Fmt.js" as Fmt

Kirigami.Page {
    id: page
    property bool appActive: true
    title: i18n("Current")
    padding: Kirigami.Units.smallSpacing

    Binding { target: Live; property: "active"; value: page.appActive && page.visible }

    property int unit: 0

    actions: [
        Kirigami.Action {
            text: page.unit === 0 ? i18n("Show power") : i18n("Show current")
            icon.name: "view-statistics"
            displayHint: Kirigami.DisplayHint.KeepVisible
            onTriggered: page.unit = page.unit === 0 ? 1 : 0
        }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        // Live value
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.largeSpacing
            Layout.rightMargin: Kirigami.Units.largeSpacing
            ColumnLayout {
                spacing: 0
                QQC2.Label {
                    text: Live.valid ? (page.unit === 0 ? Fmt.current(Live.currentMa) : Fmt.power(Live.powerMw)) : "–"
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 2.4
                    font.weight: Font.DemiBold
                    color: Live.currentMa > 0 ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.textColor
                }
                QQC2.Label {
                    text: Live.currentMa > 0 ? i18n("into the battery") : i18n("from the battery")
                    opacity: 0.7
                }
            }
            Item { Layout.fillWidth: true }
            ColumnLayout {
                spacing: 0
                QQC2.Label {
                    Layout.alignment: Qt.AlignRight
                    text: page.unit === 0 ? Fmt.power(Live.powerMw) : Fmt.current(Live.currentMa)
                }
                QQC2.Label {
                    Layout.alignment: Qt.AlignRight
                    text: Fmt.num(Live.voltageMv / 1000, 3) + " V"
                    opacity: 0.7
                }
                QQC2.Label {
                    Layout.alignment: Qt.AlignRight
                    visible: Live.external
                    text: Live.inputMw >= 0 ? i18n("Cable: %1", Fmt.power(Live.inputMw)) : i18n("Cable connected")
                    color: Kirigami.Theme.positiveTextColor
                }
            }
        }

        ChartView {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 6
            series: Live
            unit: page.unit
            interactive: false
            minSpan: 5 * 60000
            Component.onCompleted: showLast(5 * 60000)
        }

        Kirigami.Separator { Layout.fillWidth: true }

        // History
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Repeater {
                model: [
                    { label: i18n("1 h"), ms: 3600000 },
                    { label: i18n("6 h"), ms: 6 * 3600000 },
                    { label: i18n("24 h"), ms: 24 * 3600000 },
                    { label: i18n("7 d"), ms: 7 * 24 * 3600000 },
                ]
                QQC2.ToolButton {
                    Layout.fillWidth: true
                    text: modelData.label
                    onClicked: history.showLast(modelData.ms)
                }
            }
            QQC2.ToolButton {
                Layout.fillWidth: true
                text: i18n("All")
                onClicked: history.showAll()
            }
            QQC2.ToolButton {
                icon.name: "go-last"
                enabled: !history.following
                onClicked: history.showLast(history.viewEnd - history.viewStart)
                QQC2.ToolTip.text: i18n("Follow the latest values")
                QQC2.ToolTip.visible: hovered
            }
        }

        ChartView {
            id: history
            Layout.fillWidth: true
            Layout.fillHeight: true
            series: History
            unit: page.unit
            minSpan: 2 * 60000
            Component.onCompleted: showLast(6 * 3600000)

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                visible: !History.available || History.empty
                text: History.available ? i18n("No values recorded yet") : i18n("The recording service is not running")
                explanation: History.available ? "" : i18n("Start it with: systemctl enable --now vigil")
            }
        }

        // Legend
        Flow {
            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.largeSpacing
            Repeater {
                model: [
                    { color: Qt.alpha("#8e44ad", 0.16), label: i18n("Sleep") },
                    { color: Qt.alpha(Kirigami.Theme.positiveTextColor, 0.16), label: i18n("Cable") },
                    { color: Kirigami.Theme.neutralTextColor, label: i18n("Display on") },
                    { color: Qt.alpha(Kirigami.Theme.disabledTextColor, 0.22), label: i18n("Off or not recorded") },
                ]
                Row {
                    spacing: Kirigami.Units.smallSpacing
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Kirigami.Units.gridUnit * 0.8; height: width
                        color: modelData.color
                        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.2)
                    }
                    QQC2.Label { text: modelData.label; font: Kirigami.Theme.smallFont }
                }
            }
        }

        // Cursor or visible range
        Kirigami.AbstractCard {
            Layout.fillWidth: true
            contentItem: Loader {
                sourceComponent: history.showCursor ? cursorInfo : rangeInfo
            }
        }
    }

    Component {
        id: cursorInfo
        RowLayout {
            readonly property var c: history.cursor
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                QQC2.Label {
                    font.weight: Font.DemiBold
                    text: Fmt.time(c.time, true) + "   " + (c.text !== undefined ? c.text : "–")
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    visible: c.kind !== undefined
                    opacity: 0.8
                    text: {
                        if (c.kind === undefined)
                            return ""
                        var v = page.unit === 0 ? Fmt.current(c.intervalMa) : Fmt.power(c.intervalMw)
                        var what = c.kind === 1 ? i18n("Sleep") : c.kind === 2 ? i18n("Off or not recorded")
                                 : (c.brightness > 0 ? i18n("Awake, display on") : i18n("Awake, display off"))
                        if (c.external)
                            what += ", " + i18n("cable")
                        return i18n("%1: %2 from %3 to %4 (%5)", what, v, Fmt.time(c.start, false),
                                    Fmt.time(c.end, false), Fmt.duration(c.durationMs))
                    }
                }
            }
            QQC2.ToolButton {
                icon.name: "window-close"
                onClicked: history.clearCursor()
            }
        }
    }

    Component {
        id: rangeInfo
        GridLayout {
            readonly property var s: history.summary
            columns: 4
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: 0
            QQC2.Label { text: i18n("In"); opacity: 0.7 }
            QQC2.Label { text: Fmt.charge(s.chargeIn) + " · " + Fmt.energy(s.energyIn) }
            QQC2.Label { text: i18n("Average"); opacity: 0.7 }
            QQC2.Label { text: page.unit === 0 ? Fmt.current(s.avgMa) : Fmt.power(s.avgMw) }
            QQC2.Label { text: i18n("Out"); opacity: 0.7 }
            QQC2.Label { text: Fmt.charge(s.chargeOut) + " · " + Fmt.energy(s.energyOut) }
            QQC2.Label { text: i18n("Asleep"); opacity: 0.7 }
            QQC2.Label {
                readonly property real total: s.awakeMs + s.sleepMs
                text: total > 0 ? Fmt.percent(100 * s.sleepMs / total) : "–"
            }
        }
    }
}
