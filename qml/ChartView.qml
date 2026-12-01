// SPDX-License-Identifier: GPL-2.0-or-later
// A Chart with the theme colours and, if interactive, pinch and wheel zoom,
// drag to scroll and tap to place the cursor.
import QtQuick
import org.kde.kirigami as Kirigami
import Vigil

Chart {
    id: chart
    property bool interactive: true

    textColor: Kirigami.Theme.textColor
    gridColor: Qt.alpha(Kirigami.Theme.textColor, 0.12)
    lineColor: Kirigami.Theme.highlightColor
    sleepColor: Qt.alpha("#8e44ad", 0.16)
    externalColor: Qt.alpha(Kirigami.Theme.positiveTextColor, 0.16)
    gapColor: Qt.alpha(Kirigami.Theme.disabledTextColor, 0.22)
    displayColor: Kirigami.Theme.neutralTextColor
    cursorColor: Kirigami.Theme.negativeTextColor

    PinchHandler {
        enabled: chart.interactive
        target: null
        property real last: 1
        onActiveChanged: last = 1
        onActiveScaleChanged: {
            chart.zoom(activeScale / last, centroid.position.x)
            last = activeScale
        }
    }
    DragHandler {
        enabled: chart.interactive
        target: null
        maximumPointCount: 1
        xAxis.enabled: true
        yAxis.enabled: false
        property real last: 0
        onActiveChanged: last = 0
        onTranslationChanged: {
            chart.pan(translation.x - last)
            last = translation.x
        }
    }
    WheelHandler {
        enabled: chart.interactive
        target: null
        onWheel: (event) => chart.zoom(Math.pow(1.0015, event.angleDelta.y), point.position.x)
    }
    TapHandler {
        enabled: chart.interactive
        onTapped: (eventPoint) => chart.setCursorAt(eventPoint.position.x)
        onDoubleTapped: chart.clearCursor()
    }
}
