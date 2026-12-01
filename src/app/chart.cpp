// SPDX-License-Identifier: GPL-2.0-or-later
#include "chart.h"

#include <QDateTime>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QTimeZone>
#include <cmath>

namespace vigil {

namespace {

double niceStep(double raw)
{
    if (!(raw > 0))
        return 1;
    const double p = std::pow(10.0, std::floor(std::log10(raw)));
    const double m = raw / p;
    return (m <= 1 ? 1 : m <= 2 ? 2 : m <= 5 ? 5 : 10) * p;
}

constexpr double kSec = 1000, kMin = 60 * kSec, kHour = 60 * kMin, kDay = 24 * kHour;
const double kTimeSteps[] = {kSec,      2 * kSec,  5 * kSec,  10 * kSec, 15 * kSec, 30 * kSec,
                             kMin,      2 * kMin,  5 * kMin,  10 * kMin, 15 * kMin, 30 * kMin,
                             kHour,     2 * kHour, 3 * kHour, 6 * kHour, 12 * kHour, kDay,
                             2 * kDay,  7 * kDay,  14 * kDay, 28 * kDay};

double localOffsetMs(double t)
{
    return double(QDateTime::fromMSecsSinceEpoch(qint64(t)).offsetFromUtc()) * 1000.0;
}

} // namespace

Chart::Chart(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setOpaquePainting(false);
    connect(this, &Chart::colorsChanged, this, [this] { update(); });
}

void Chart::setSeries(Series *s)
{
    if (s == m_series)
        return;
    if (m_series)
        disconnect(m_series, nullptr, this, nullptr);
    m_series = s;
    if (s)
        connect(s, &Series::changed, this, &Chart::onSeriesChanged);
    Q_EMIT seriesChanged();
    if (m_following)
        showLast(m_followSpan);
    else
        onSeriesChanged();
}

void Chart::onSeriesChanged()
{
    if (m_following && m_series && !m_series->empty()) {
        const double span = m_end - m_start;
        setView(m_series->last() - span, m_series->last(), true);
        return;
    }
    updateSummary();
    updateCursor();
    update();
}

void Chart::setFollowing(bool f)
{
    if (f == m_following)
        return;
    m_following = f;
    Q_EMIT followingChanged();
    if (f)
        onSeriesChanged();
}

void Chart::setUnit(int u)
{
    if (u == m_unit)
        return;
    m_unit = u;
    Q_EMIT unitChanged();
    updateCursor();
    update();
}

void Chart::setMinSpan(double ms)
{
    m_minSpan = std::max(1000.0, ms);
    setView(m_start, m_end, true);
}

QRectF Chart::plotRect() const
{
    const QFontMetricsF fm(QGuiApplication::font());
    const double left = fm.horizontalAdvance(QStringLiteral("-0000 mW")) + 8;
    const double bottom = fm.height() + 6;
    const double top = fm.height() / 2 + 2;
    return QRectF(left, top, std::max(1.0, width() - left - 6), std::max(1.0, height() - top - bottom));
}

void Chart::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    updateCursor();
    update();
}

void Chart::clampView(double *start, double *end) const
{
    double span = std::max(m_minSpan, *end - *start);
    if (m_series && !m_series->empty()) {
        const double first = m_series->first(), last = m_series->last();
        span = std::min(span, std::max(m_minSpan, (last - first) * 1.1));
        double s = *start, e = s + span;
        if (e > last + span * 0.05) {
            e = last + span * 0.05;
            s = e - span;
        }
        if (s < first - span * 0.05) {
            s = first - span * 0.05;
            e = s + span;
        }
        *start = s;
        *end = e;
        return;
    }
    *end = *start + span;
}

void Chart::setView(double start, double end, bool keepFollowing)
{
    clampView(&start, &end);
    const bool changed = start != m_start || end != m_end;
    m_start = start;
    m_end = end;
    if (!keepFollowing && m_series && !m_series->empty()) {
        const bool atEnd = m_end >= m_series->last() - (m_end - m_start) * 0.01;
        if (atEnd != m_following) {
            m_following = atEnd;
            Q_EMIT followingChanged();
        }
    }
    if (m_following)
        m_followSpan = m_end - m_start;
    if (changed)
        Q_EMIT viewChanged();
    updateSummary();
    updateCursor();
    update();
}

void Chart::zoom(double factor, double x)
{
    if (!(factor > 0))
        return;
    const QRectF r = plotRect();
    const double span = m_end - m_start;
    double anchor = m_start + std::clamp((x - r.left()) / r.width(), 0.0, 1.0) * span;
    if (m_following)
        anchor = m_end;
    const double s = anchor - (anchor - m_start) / factor;
    const double e = s + span / factor;
    setView(s, e, m_following);
}

void Chart::pan(double dx)
{
    const double dt = dx / plotRect().width() * (m_end - m_start);
    setView(m_start - dt, m_end - dt);
}

void Chart::showLast(double ms)
{
    m_followSpan = ms;
    if (!m_following) {
        m_following = true;
        Q_EMIT followingChanged();
    }
    const double last = m_series && !m_series->empty() ? m_series->last()
                                                       : double(QDateTime::currentMSecsSinceEpoch());
    setView(last - ms, last, true);
}

void Chart::showAll()
{
    if (!m_series || m_series->empty())
        return;
    const double span = m_series->last() - m_series->first();
    showLast(std::max(m_minSpan, span * 1.02));
}

void Chart::setCursorAt(double x)
{
    const QRectF r = plotRect();
    m_cursorT = m_start + std::clamp((x - r.left()) / r.width(), 0.0, 1.0) * (m_end - m_start);
    updateCursor();
    update();
}

void Chart::clearCursor()
{
    m_cursorT = -1;
    updateCursor();
    update();
}

double Chart::value(const Interval &iv) const
{
    return m_unit == 0 ? double(iv.ma) : double(iv.mw);
}

void Chart::computeColumns(int count, double start, double end)
{
    m_cols.fill(Column(), count);
    if (!m_series || count <= 0)
        return;
    const QVector<Interval> &iv = m_series->intervals();
    const double tp = (end - start) / count;
    int k = m_series->indexAfter(qint64(start));
    for (int c = 0; c < count; ++c) {
        const double c0 = start + c * tp, c1 = c0 + tp;
        Column &col = m_cols[c];
        for (int m = k; m < iv.size() && double(iv[m].t0) < c1; ++m) {
            const Interval &i = iv[m];
            const double ov = std::min(double(i.t1), c1) - std::max(double(i.t0), c0);
            if (ov <= 0)
                continue;
            col.covered += ov;
            if (i.kind == Interval::Sleep)
                col.sleep += ov;
            if (i.kind == Interval::Gap)
                col.gap += ov;
            if (i.flags & Interval::External)
                col.external += ov;
            if (i.kind == Interval::Awake && i.brightness > 0)
                col.display += ov;
            if (i.flags & Interval::Invalid)
                continue;
            const double v = value(i);
            if (!col.has) {
                col.lo = col.hi = v;
                col.has = true;
            } else {
                col.lo = std::min(col.lo, v);
                col.hi = std::max(col.hi, v);
            }
            col.sum += v * ov;
            col.weight += ov;
        }
        while (k < iv.size() && double(iv[k].t1) <= c1)
            ++k;
    }
}

QString Chart::formatValue(double v, double step) const
{
    const double big = std::max(std::fabs(m_yLo), std::fabs(m_yHi));
    const QString small = m_unit == 0 ? QStringLiteral("mA") : QStringLiteral("mW");
    const QString large = m_unit == 0 ? QStringLiteral("A") : QStringLiteral("W");
    if (big >= 1000) {
        const int d = std::clamp(int(-std::floor(std::log10(step / 1000.0) + 1e-9)), 0, 3);
        return QString::number(v / 1000.0, 'f', d) + QLatin1Char(' ') + large;
    }
    const int d = std::clamp(int(-std::floor(std::log10(step) + 1e-9)), 0, 2);
    return QString::number(v, 'f', d) + QLatin1Char(' ') + small;
}

void Chart::paint(QPainter *p)
{
    const QRectF r = plotRect();
    const QFontMetricsF fm(p->font());
    if (m_background.alpha() > 0)
        p->fillRect(boundingRect(), m_background);

    const int count = int(std::ceil(r.width()));
    computeColumns(count, m_start, m_end);
    const double span = m_end - m_start;
    auto xOf = [&](double t) { return r.left() + (t - m_start) / span * r.width(); };

    // Value range.
    double lo = 0, hi = 0;
    bool any = false;
    for (const Column &c : m_cols) {
        if (!c.has)
            continue;
        // The scale follows the mean line; the range band is clipped.
        lo = std::min(lo, c.mean());
        hi = std::max(hi, c.mean());
        any = true;
    }
    if (hi - lo < 1) {
        hi += 5;
        lo -= 5;
    }
    const double yStep = niceStep((hi - lo) / std::max(2.0, r.height() / (fm.height() * 2.2)));
    lo = std::floor(lo / yStep) * yStep;
    hi = std::ceil(hi / yStep) * yStep;
    m_yLo = lo;
    m_yHi = hi;
    auto yOf = [&](double v) { return r.bottom() - (v - lo) / (hi - lo) * r.height(); };

    // Backgrounds: gaps, sleep, external supply.
    p->setRenderHint(QPainter::Antialiasing, false);
    for (int c = 0; c < count; ++c) {
        const Column &col = m_cols[c];
        if (col.covered <= 0)
            continue;
        const QRectF cr(r.left() + c, r.top(), 1, r.height());
        if (col.gap * 2 > col.covered)
            p->fillRect(cr, m_gap);
        if (col.sleep * 2 > col.covered)
            p->fillRect(cr, m_sleep);
        if (col.external * 2 > col.covered)
            p->fillRect(cr, m_external);
        if (col.display * 2 > col.covered)
            p->fillRect(QRectF(cr.left(), r.bottom() - 3, 1, 3), m_display);
    }

    // Grid and labels.
    p->setPen(m_grid);
    p->setFont(QGuiApplication::font());
    for (double v = lo; v <= hi + yStep / 2; v += yStep) {
        const double y = std::round(yOf(v)) + 0.5;
        QColor lineColor = m_grid;
        if (std::fabs(v) < yStep / 2) {
            lineColor = m_text;
            lineColor.setAlphaF(0.5);
        }
        p->setPen(lineColor);
        p->drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        p->setPen(m_text);
        const QString label = formatValue(std::fabs(v) < yStep / 2 ? 0.0 : v, yStep);
        p->drawText(QRectF(0, y - fm.height() / 2, r.left() - 6, fm.height()), Qt::AlignRight | Qt::AlignVCenter,
                    label);
    }
    const double labelPx = fm.horizontalAdvance(QStringLiteral("00:00:00")) + 16;
    double tStep = kTimeSteps[std::size(kTimeSteps) - 1];
    for (double s : kTimeSteps) {
        if (s / span * r.width() >= labelPx) {
            tStep = s;
            break;
        }
    }
    const double off = localOffsetMs(m_start);
    double t = std::ceil((m_start + off) / tStep) * tStep - off;
    if (tStep >= 7 * kDay) {
        // Weeks start on Monday 00:00 local; the epoch was a Thursday.
        t = std::ceil((m_start + off - 4 * kDay) / tStep) * tStep - off + 4 * kDay;
    }
    for (; t <= m_end; t += tStep) {
        const double x = std::round(xOf(t)) + 0.5;
        if (x < r.left() || x > r.right())
            continue;
        p->setPen(m_grid);
        p->drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        const QDateTime dt = QDateTime::fromMSecsSinceEpoch(qint64(t));
        QString fmt;
        if (tStep >= kDay || (dt.time().hour() == 0 && dt.time().minute() == 0 && dt.time().second() == 0))
            fmt = QStringLiteral("dd.MM.");
        else if (tStep < kMin)
            fmt = QStringLiteral("HH:mm:ss");
        else
            fmt = QStringLiteral("HH:mm");
        p->setPen(m_text);
        const QString label = dt.toString(fmt);
        const double lw = fm.horizontalAdvance(label);
        const double lx = std::clamp(x - lw / 2, 0.0, width() - lw);
        p->drawText(QRectF(lx, r.bottom() + 3, lw + 1, fm.height()), Qt::AlignLeft | Qt::AlignTop, label);
    }

    // Data: range band and mean line.
    if (any) {
        p->setRenderHint(QPainter::Antialiasing, true);
        p->save();
        p->setClipRect(r);
        QColor band = m_line;
        band.setAlphaF(0.3);
        p->setPen(QPen(band, 1.0));
        for (int c = 0; c < count; ++c) {
            const Column &col = m_cols[c];
            if (col.has && col.hi > col.lo)
                p->drawLine(QPointF(r.left() + c + 0.5, yOf(col.lo)), QPointF(r.left() + c + 0.5, yOf(col.hi)));
        }
        QPainterPath path;
        bool open = false;
        for (int c = 0; c < count; ++c) {
            const Column &col = m_cols[c];
            if (!col.has) {
                open = false;
                continue;
            }
            const QPointF pt(r.left() + c + 0.5, yOf(col.mean()));
            if (open)
                path.lineTo(pt);
            else
                path.moveTo(pt);
            open = true;
        }
        QPen pen(m_line, 2.0);
        pen.setJoinStyle(Qt::RoundJoin);
        p->setPen(pen);
        p->drawPath(path);
        p->restore();
    }

    // Cursor with guide lines.
    if (m_cursorT >= 0 && m_cursorT >= m_start && m_cursorT <= m_end) {
        p->setRenderHint(QPainter::Antialiasing, true);
        const double x = xOf(m_cursorT);
        QPen pen(m_cursorColor, 1.5);
        p->setPen(pen);
        p->drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        if (m_cursorInfo.contains(QStringLiteral("value"))) {
            const double v = m_cursorInfo.value(QStringLiteral("value")).toDouble();
            const double y = yOf(v);
            pen.setStyle(Qt::DashLine);
            p->setPen(pen);
            p->drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
            p->setBrush(m_cursorColor);
            p->setPen(Qt::NoPen);
            p->drawEllipse(QPointF(x, y), 4, 4);
            const QString label = formatValue(v, yStep / 10);
            const double w = fm.horizontalAdvance(label) + 8;
            const QRectF box(std::max(0.0, r.left() - w - 2), y - fm.height() / 2 - 1, w, fm.height() + 2);
            p->drawRoundedRect(box, 3, 3);
            p->setPen(Qt::white);
            p->drawText(box, Qt::AlignCenter, label);
        }
    }
}

void Chart::updateSummary()
{
    QVariantMap m;
    if (m_series)
        m = m_series->stats(m_start, m_end);
    m[QStringLiteral("from")] = m_start;
    m[QStringLiteral("to")] = m_end;
    if (m != m_summary) {
        m_summary = m;
        Q_EMIT summaryChanged();
    }
}

void Chart::updateCursor()
{
    QVariantMap m;
    if (m_cursorT >= 0 && m_series) {
        const QRectF r = plotRect();
        const double tp = (m_end - m_start) / r.width();
        const double c0 = m_cursorT - tp / 2, c1 = m_cursorT + tp / 2;
        const QVector<Interval> &iv = m_series->intervals();
        double sum = 0, weight = 0;
        for (int i = m_series->indexAfter(qint64(c0)); i < iv.size() && double(iv[i].t0) < c1; ++i) {
            const double ov = std::min(double(iv[i].t1), c1) - std::max(double(iv[i].t0), c0);
            if (ov <= 0 || (iv[i].flags & Interval::Invalid))
                continue;
            sum += value(iv[i]) * ov;
            weight += ov;
        }
        m[QStringLiteral("time")] = m_cursorT;
        if (weight > 0) {
            m[QStringLiteral("value")] = sum / weight;
            m[QStringLiteral("text")] = formatValue(sum / weight, niceStep((m_yHi - m_yLo) / 50));
        }
        const int i = m_series->indexAfter(qint64(m_cursorT));
        if (i < iv.size() && double(iv[i].t0) <= m_cursorT) {
            const Interval &in = iv[i];
            m[QStringLiteral("kind")] = int(in.kind);
            m[QStringLiteral("start")] = double(in.t0);
            m[QStringLiteral("end")] = double(in.t1);
            m[QStringLiteral("durationMs")] = double(in.durationMs);
            m[QStringLiteral("external")] = bool(in.flags & Interval::External);
            m[QStringLiteral("brightness")] = int(in.brightness);
            if (!(in.flags & Interval::Invalid)) {
                m[QStringLiteral("intervalMa")] = double(in.ma);
                m[QStringLiteral("intervalMw")] = double(in.mw);
            }
        }
    }
    if (m != m_cursorInfo) {
        m_cursorInfo = m;
        Q_EMIT cursorChanged();
    }
}

} // namespace vigil
