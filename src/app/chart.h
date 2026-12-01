// SPDX-License-Identifier: GPL-2.0-or-later
// Chart of a Series over time: one column per pixel with the time weighted
// mean (line) and the range of the interval averages (band) inside it,
// backgrounds for sleep, external supply and gaps, a strip for the display.
#pragma once

#include "series.h"

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QVariantMap>

namespace vigil {

class Chart : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(vigil::Series *series READ series WRITE setSeries NOTIFY seriesChanged)
    Q_PROPERTY(double viewStart READ viewStart NOTIFY viewChanged)
    Q_PROPERTY(double viewEnd READ viewEnd NOTIFY viewChanged)
    Q_PROPERTY(bool following READ following WRITE setFollowing NOTIFY followingChanged)
    Q_PROPERTY(int unit READ unit WRITE setUnit NOTIFY unitChanged)  // 0 mA, 1 W
    Q_PROPERTY(double minSpan READ minSpan WRITE setMinSpan NOTIFY viewChanged)
    Q_PROPERTY(bool showCursor READ showCursor NOTIFY cursorChanged)
    Q_PROPERTY(QVariantMap cursor READ cursor NOTIFY cursorChanged)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY summaryChanged)
    Q_PROPERTY(QColor textColor MEMBER m_text NOTIFY colorsChanged)
    Q_PROPERTY(QColor gridColor MEMBER m_grid NOTIFY colorsChanged)
    Q_PROPERTY(QColor lineColor MEMBER m_line NOTIFY colorsChanged)
    Q_PROPERTY(QColor sleepColor MEMBER m_sleep NOTIFY colorsChanged)
    Q_PROPERTY(QColor externalColor MEMBER m_external NOTIFY colorsChanged)
    Q_PROPERTY(QColor gapColor MEMBER m_gap NOTIFY colorsChanged)
    Q_PROPERTY(QColor displayColor MEMBER m_display NOTIFY colorsChanged)
    Q_PROPERTY(QColor cursorColor MEMBER m_cursorColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor backgroundColor MEMBER m_background NOTIFY colorsChanged)
public:
    explicit Chart(QQuickItem *parent = nullptr);

    Series *series() const { return m_series; }
    void setSeries(Series *s);
    double viewStart() const { return m_start; }
    double viewEnd() const { return m_end; }
    bool following() const { return m_following; }
    void setFollowing(bool f);
    int unit() const { return m_unit; }
    void setUnit(int u);
    double minSpan() const { return m_minSpan; }
    void setMinSpan(double ms);
    bool showCursor() const { return m_cursorT >= 0; }
    QVariantMap cursor() const { return m_cursorInfo; }
    QVariantMap summary() const { return m_summary; }

    // Zooms the time axis around pixel x by factor (> 1 zooms in).
    Q_INVOKABLE void zoom(double factor, double x);
    // Moves the view by dx pixels (positive shows earlier data).
    Q_INVOKABLE void pan(double dx);
    // Shows the last `ms` milliseconds and follows new data.
    Q_INVOKABLE void showLast(double ms);
    Q_INVOKABLE void showAll();
    Q_INVOKABLE void setCursorAt(double x);
    Q_INVOKABLE void clearCursor();

    void paint(QPainter *p) override;

Q_SIGNALS:
    void seriesChanged();
    void viewChanged();
    void followingChanged();
    void unitChanged();
    void cursorChanged();
    void summaryChanged();
    void colorsChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    struct Column {
        bool has = false;
        double sum = 0, weight = 0, lo = 0, hi = 0;
        double sleep = 0, external = 0, gap = 0, display = 0, covered = 0;
        double mean() const { return weight > 0 ? sum / weight : 0; }
    };

    void onSeriesChanged();
    void setView(double start, double end, bool keepFollowing = false);
    void clampView(double *start, double *end) const;
    void computeColumns(int count, double start, double end);
    double value(const Interval &iv) const;
    QRectF plotRect() const;
    void updateCursor();
    void updateSummary();
    QString formatValue(double v, double step) const;

    QPointer<Series> m_series;
    double m_start = 0, m_end = 3600000;
    double m_minSpan = 60000;
    bool m_following = true;
    double m_followSpan = 6 * 3600000.0;
    int m_unit = 0;
    double m_cursorT = -1;
    QVariantMap m_cursorInfo;
    QVariantMap m_summary;
    QVector<Column> m_cols;
    double m_yLo = 0, m_yHi = 0;
    QColor m_text = Qt::black, m_grid = QColor(0, 0, 0, 40), m_line = QColor(0x3d, 0xae, 0xe9);
    QColor m_sleep = QColor(0x3d, 0xae, 0xe9, 40), m_external = QColor(0x27, 0xae, 0x60, 40);
    QColor m_gap = QColor(127, 127, 127, 50), m_display = QColor(0xf6, 0x74, 0x00);
    QColor m_cursorColor = QColor(0xda, 0x44, 0x53), m_background = Qt::transparent;
};

} // namespace vigil
