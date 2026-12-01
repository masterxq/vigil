// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Vigil
import "Fmt.js" as Fmt

Kirigami.ScrollablePage {
    id: page
    title: i18n("Sleep")

    readonly property var day: {
        History.records
        var now = Date.now()
        return History.stats(now - 24 * 3600000, now)
    }

    header: Kirigami.AbstractCard {
        contentItem: GridLayout {
            columns: 2
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: 0
            QQC2.Label {
                Layout.columnSpan: 2
                text: i18n("Last 24 hours")
                font.weight: Font.DemiBold
            }
            QQC2.Label { text: i18n("Asleep"); opacity: 0.7 }
            QQC2.Label {
                readonly property real total: page.day.awakeMs + page.day.sleepMs
                text: total > 0 ? i18n("%1 (%2)", Fmt.percent(100 * page.day.sleepMs / total),
                                       Fmt.duration(page.day.sleepMs)) : "–"
            }
            QQC2.Label { text: i18n("Sleeps"); opacity: 0.7 }
            QQC2.Label { text: page.day.sleeps }
            QQC2.Label { text: i18n("Average asleep"); opacity: 0.7 }
            QQC2.Label { text: Fmt.current(page.day.avgSleepMa) }
            QQC2.Label { text: i18n("Average awake"); opacity: 0.7 }
            QQC2.Label { text: Fmt.current(page.day.avgAwakeMa) }
        }
    }

    ListView {
        id: list
        model: { History.records; return History.sleeps(300) }
        delegate: QQC2.ItemDelegate {
            width: ListView.view.width
            contentItem: ColumnLayout {
                spacing: 0
                RowLayout {
                    QQC2.Label {
                        text: Fmt.time(modelData.start, true) + " – " + Fmt.time(modelData.end, false)
                    }
                    Item { Layout.fillWidth: true }
                    QQC2.Label {
                        text: Fmt.current(modelData.ma)
                        font.weight: Font.DemiBold
                    }
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    opacity: 0.7
                    font: Kirigami.Theme.smallFont
                    text: Fmt.duration(modelData.durationMs) + " · "
                          + (modelData.sources ? i18n("woken by %1", modelData.sources)
                             : modelData.irq !== undefined && modelData.irq >= 0 ? i18n("woken by IRQ %1", modelData.irq)
                             : i18n("wake source unknown"))
                }
            }
        }
        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: list.count === 0
            text: i18n("No sleep recorded yet")
        }
    }
}
