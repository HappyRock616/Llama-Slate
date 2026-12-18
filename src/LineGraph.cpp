// Llama Slate: a small line graph for QML (no Qt Charts needed).
#include "LineGraph.h"

#include <QPainter>
#include <QPainterPath>
#include <cmath>

LineGraph::LineGraph(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void LineGraph::setSeries(const QVariantList& s)
{
    m_series = s;
    // A round scale above the highest value, so the lines don't jump around every second
    double top = m_max;
    if(top <= 0)
    {
        for(const QVariant& v : m_series)
            for(const QVariant& x : v.toMap()["values"].toList())
                top = qMax(top, x.toDouble());
        const double steps[] = { 1, 2, 5, 10, 20, 25, 50, 75, 100, 150, 200, 250, 500, 1000, 2000, 5000, 10000 };
        double pick = steps[0];
        for(double st : steps)
        {
            pick = st;
            if(st >= top * 1.1) break;
        }
        top = qMax(top * 1.1, pick);
    }
    m_shownMax = top > 0 ? top : 1;
    update();
    emit changed();
}

void LineGraph::paint(QPainter* p)
{
    const QRectF r(0.5, 0.5, width() - 1, height() - 1);
    if(r.width() < 4 || r.height() < 4)
        return;
    p->setRenderHint(QPainter::Antialiasing, true);

    // Grid: three faint lines
    p->setPen(QPen(m_grid, 1));
    for(int i = 1; i <= 3; i++)
    {
        const double y = r.top() + r.height() * i / 4.0;
        p->drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
    }

    const double dx = r.width() / double(m_capacity - 1);
    for(const QVariant& v : m_series)
    {
        const QVariantMap s = v.toMap();
        const QVariantList vals = s["values"].toList();
        if(vals.size() < 2)
            continue;
        const QColor c(s["color"].toString());
        QPainterPath line;
        const int first = qMax(0, int(vals.size()) - m_capacity);
        for(int i = first; i < vals.size(); i++)
        {
            const double x = r.right() - dx * double(vals.size() - 1 - i);
            const double y = r.bottom() - r.height() * qBound(0.0, vals[i].toDouble() / m_shownMax, 1.0);
            if(i == first) line.moveTo(x, y);
            else           line.lineTo(x, y);
        }
        if(s["fill"].toBool())
        {
            QPainterPath area = line;
            area.lineTo(line.currentPosition().x(), r.bottom());
            area.lineTo(line.elementAt(0).x, r.bottom());
            area.closeSubpath();
            QLinearGradient g(0, r.top(), 0, r.bottom());
            QColor top = c; top.setAlphaF(0.30f);
            QColor bot = c; bot.setAlphaF(0.02f);
            g.setColorAt(0, top);
            g.setColorAt(1, bot);
            p->fillPath(area, g);
        }
        p->setPen(QPen(c, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPath(line);
    }
}
