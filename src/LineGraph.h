// Llama Slate: a small line graph for QML (no Qt Charts needed).
#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QVariantList>

class LineGraph : public QQuickPaintedItem
{
    Q_OBJECT
    // series: [{ values: [numbers, oldest first], color: "#rrggbb", fill: bool }]
    Q_PROPERTY(QVariantList series READ series WRITE setSeries NOTIFY changed)
    Q_PROPERTY(double maxValue READ maxValue WRITE setMaxValue NOTIFY changed)      // 0 = from the data
    Q_PROPERTY(int capacity READ capacity WRITE setCapacity NOTIFY changed)         // samples across the width
    Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY changed)
    Q_PROPERTY(double shownMax READ shownMax NOTIFY changed)                        // the scale actually used

public:
    explicit LineGraph(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;

    QVariantList series() const     { return m_series; }
    double       maxValue() const   { return m_max; }
    int          capacity() const   { return m_capacity; }
    QColor       gridColor() const  { return m_grid; }
    double       shownMax() const   { return m_shownMax; }
    void setSeries(const QVariantList& s);
    void setMaxValue(double v)      { m_max = v; update(); emit changed(); }
    void setCapacity(int c)         { m_capacity = qMax(2, c); update(); emit changed(); }
    void setGridColor(const QColor& c) { m_grid = c; update(); emit changed(); }

signals:
    void changed();

private:
    QVariantList m_series;
    double       m_max = 0;
    double       m_shownMax = 1;
    int          m_capacity = 300;
    QColor       m_grid = QColor(255, 255, 255, 25);
};
