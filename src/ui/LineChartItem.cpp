#include "LineChartItem.h"

#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QQuickWindow>
#include <QtMath>

namespace {

double niceMax(double raw) {
    if (raw <= 0) return 1.0;
    const double mag = std::pow(10.0, std::floor(std::log10(raw)));
    for (const double m : {1.0, 2.0, 2.5, 5.0, 10.0})
        if (m * mag >= raw) return m * mag;
    return 10.0 * mag;
}

// Input KiB/s -> "512 KiB/s" / "1.5 MiB/s" style label.
QString fmtKiB(double v) {
    if (v >= 1024.0 * 1024.0) return QString::number(v / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" MiB/s");
    if (v >= 10.0 * 1024.0) return QString::number(v / 1024.0, 'f', 0) + QStringLiteral(" KiB/s");
    return QString::number(qMax(0, int(v))) + QStringLiteral(" KiB/s");
}

} // namespace

LineChartItem::LineChartItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::NoButton);
    animTimer_.setInterval(33); // ~30 fps transitions
    connect(&animTimer_, &QTimer::timeout, this, &LineChartItem::stepAnimation);
}

void LineChartItem::adopt(const QVariantList &v, QVector<double> &targets, QVector<double> &values) {
    targets.clear();
    targets.reserve(v.size());
    for (const auto &x : v) targets.append(x.toDouble());
    if (values.size() != targets.size()) {
        // adopt incoming history (window resized or collector reseeded)
        values = targets;
    }
}

// Effective visibility: QQuickItem::isVisible() already accounts for every
// ancestor, so a Loader on a hidden page reports false. Window state covers
// minimize and the hide-to-tray path, where the items stay "visible".
bool LineChartItem::canRender() const {
    if (!isVisible()) return false;
    const QQuickWindow *w = window();
    if (!w || !w->isVisible()) return false;
    const QWindow::Visibility v = w->visibility();
    return v != QWindow::Hidden && v != QWindow::Minimized;
}

bool LineChartItem::differs(const QVector<double> &values, const QVector<double> &targets) {
    if (values.size() != targets.size()) return true;
    for (int i = 0; i < targets.size(); ++i)
        if (qAbs(targets[i] - values[i]) > 0.01) return true;
    return false;
}

void LineChartItem::syncAnimation() {
    if (!canRender()) {
        // Snap instead of queueing frames: on reveal the chart shows the current
        // data immediately rather than replaying the motion it missed while off.
        values_ = targets_;
        values2_ = targets2_;
        animTimer_.stop();
        return;
    }
    if (!animTimer_.isActive() && (differs(values_, targets_) || differs(values2_, targets2_)))
        animTimer_.start();
    update();
}

void LineChartItem::setSeries(const QVariantList &v) {
    adopt(v, targets_, values_);
    syncAnimation();
    emit seriesChanged();
}

void LineChartItem::setSeries2(const QVariantList &v) {
    adopt(v, targets2_, values2_);
    syncAnimation();
    emit series2Changed();
}

void LineChartItem::itemChange(ItemChange change, const ItemChangeData &value) {
    switch (change) {
    case ItemVisibleHasChanged:
        if (!value.boolValue) {
            animTimer_.stop(); // hidden: nothing to interpolate and nothing to draw
            break;
        }
        syncAnimation(); // revealed: redraw now, do not wait for the next collector tick
        break;
    case ItemSceneChange:
        if (!value.window) animTimer_.stop(); // detached from the window (page unload)
        break;
    default:
        break;
    }
    QQuickPaintedItem::itemChange(change, value);
}

void LineChartItem::stepAnimation() {
    // Safety net independent of change delivery: a hidden chart stops itself
    // within one tick instead of animating 30 times a second off-screen.
    if (!canRender()) { syncAnimation(); return; }
    bool done = true;
    auto step = [&done](const QVector<double> &targets, QVector<double> &values) {
        if (values.size() != targets.size()) { values = targets; return; }
        for (int i = 0; i < targets.size(); ++i) {
            const double d = targets[i] - values[i];
            if (qAbs(d) > 0.01) { values[i] += d * 0.35; done = false; }
            else values[i] = targets[i];
        }
    };
    step(targets_, values_);
    step(targets2_, values2_);
    update();
    if (done) animTimer_.stop();
}

void LineChartItem::paint(QPainter *p) {
    const QRectF r = boundingRect();
    if (r.width() < 4 || r.height() < 4) return;

    p->setRenderHint(QPainter::Antialiasing);

    // Axis label gutters (only when the respective labels are requested).
    const bool hasY = !axisUnit_.isEmpty() || axisBytes_;
    const bool hasX = windowSeconds_ > 0;
    const qreal gutterR = hasY ? (axisBytes_ ? 58 : 40) : 0;
    const qreal gutterB = hasX ? 15 : 0;
    const QRectF plot(r.left(), r.top(), r.width() - gutterR, r.height() - gutterB);
    if (plot.width() < 4 || plot.height() < 4) return;

    QFont labelFont = p->font();
    labelFont.setPixelSize(10);
    const QColor labelColor(146, 152, 163);

    if (showGrid_) {
        QPen grid(QColor(255, 255, 255, 18));
        grid.setWidthF(1);
        p->setPen(grid);
        for (int i = 1; i < 4; ++i) {
            const qreal y = plot.top() + plot.height() * i / 4.0;
            p->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            if (hasX) {
                const qreal x = plot.left() + plot.width() * i / 4.0;
                p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            }
        }
    }

    if (values_.size() < 2 && values2_.size() < 2) {
        p->setPen(QPen(QColor(146, 152, 163, 120), 1));
        p->drawText(plot, Qt::AlignCenter, QStringLiteral("—"));
        return;
    }

    double peak = 0;
    for (double v : values_) peak = std::max(peak, v);
    for (double v : values2_) peak = std::max(peak, v);
    double hi = maxValue_;
    if (hi <= 0) hi = niceMax(peak < 1.0 ? 1.0 : peak * 1.15);

    auto polyline = [plot, hi](const QVector<double> &vals) {
        QPolygonF poly;
        const int n = vals.size();
        if (n < 2) return poly;
        poly.reserve(n);
        for (int i = 0; i < n; ++i) {
            const qreal x = plot.left() + plot.width() * qreal(i) / (n - 1);
            const qreal y = plot.bottom() - plot.height() * qBound(0.0, vals[i] / hi, 1.0);
            poly.append(QPointF(x, y));
        }
        return poly;
    };

    struct S { const QVector<double> *vals; QColor line, area; };
    // secondary first so the primary line stays on top
    const S list[2] = {
        {&values2_, lineColor2_, fillColor2_},
        {&values_, lineColor_, fillColor_},
    };
    for (const S &s : list) {
        const QPolygonF poly = polyline(*s.vals);
        if (poly.size() < 2) continue;
        if (showFill_) {
            QPolygonF area = poly;
            area.append(QPointF(plot.right(), plot.bottom()));
            area.append(QPointF(plot.left(), plot.bottom()));
            QLinearGradient grad(plot.topLeft(), plot.bottomLeft());
            QColor top = s.area;
            grad.setColorAt(0, top);
            grad.setColorAt(1, QColor(top.red(), top.green(), top.blue(), 0));
            QPainterPath areaPath;
            areaPath.addPolygon(area);
            p->fillPath(areaPath, grad);
        }
        p->setPen(QPen(s.line, lineWidth_, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPolyline(poly);
    }

    if (hasY) {
        p->setFont(labelFont);
        p->setPen(labelColor);
        for (int i = 0; i <= 4; ++i) {
            const qreal y = plot.top() + plot.height() * i / 4.0;
            const double v = hi * (4 - i) / 4.0;
            const QString text = axisBytes_ ? fmtKiB(v) : QString::number(int(v)) + axisUnit_;
            // Clamp the 14px label box inside the item: the topmost gridline sits
            // at plot.top(), so its vertically-centred text would otherwise have
            // its upper half cut off by the canvas edge.
            const qreal boxY = qBound(r.top(), y - 7, r.bottom() - 14);
            p->drawText(QRectF(plot.right() + 2, boxY, gutterR - 2, 14),
                        Qt::AlignLeft | Qt::AlignVCenter, text);
        }
    }
    if (hasX) {
        p->setFont(labelFont);
        p->setPen(labelColor);
        const QString left = QStringLiteral("%1 s").arg(windowSeconds_);
        p->drawText(QRectF(plot.left(), plot.bottom() + 1, 60, 13), Qt::AlignLeft, left);
        p->drawText(QRectF(plot.right() - 60, plot.bottom() + 1, 60, 13), Qt::AlignRight,
                    QStringLiteral("0 s"));
    }
}
