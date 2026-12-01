// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

function num(v, digits) {
    return Number(v).toLocaleString(Qt.locale(), 'f', digits)
}

function current(ma) {
    if (ma === undefined || ma === null || isNaN(ma))
        return "–"
    if (Math.abs(ma) >= 1000)
        return num(ma / 1000, 2) + " A"
    return num(ma, Math.abs(ma) < 10 ? 1 : 0) + " mA"
}

function power(mw) {
    if (mw === undefined || mw === null || isNaN(mw))
        return "–"
    if (Math.abs(mw) >= 1000)
        return num(mw / 1000, 2) + " W"
    return num(mw, 0) + " mW"
}

function charge(mah) {
    if (mah === undefined || mah === null || isNaN(mah))
        return "–"
    if (Math.abs(mah) >= 1000)
        return num(mah / 1000, 2) + " Ah"
    return num(mah, Math.abs(mah) < 10 ? 1 : 0) + " mAh"
}

function energy(mwh) {
    if (mwh === undefined || mwh === null || isNaN(mwh))
        return "–"
    if (Math.abs(mwh) >= 1000)
        return num(mwh / 1000, 2) + " Wh"
    return num(mwh, 0) + " mWh"
}

function duration(ms) {
    if (ms === undefined || ms === null || isNaN(ms))
        return "–"
    var s = Math.round(ms / 1000)
    var d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60)
    if (d > 0)
        return d + " d " + h + " h"
    if (h > 0)
        return h + " h " + m + " min"
    if (m > 0)
        return m + " min " + (s % 60) + " s"
    return s + " s"
}

function time(ms, withDate) {
    var d = new Date(ms)
    return Qt.formatDateTime(d, withDate ? "dd.MM. HH:mm:ss" : "HH:mm:ss")
}

function percent(v) {
    return num(v, 0) + " %"
}
