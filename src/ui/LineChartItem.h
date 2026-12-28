#pragma once

#include <QQuickPaintedItem>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Lightweight live line/area chart. Values animate toward their targets so
// updates every second read as smooth motion instead of jumps.
class LineChartItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList series READ series WRITE setSeries NOTIFY seriesChanged)
    Q_PROPERTY(QVariantList series2 READ series2 WRITE setSeries2 NOTIFY series2Changed)
    Q_PROPERTY(QColor lineColor READ lineColor WRITE setLineColor NOTIFY lineColorChanged)
    Q_PROPERTY(QColor areaColor READ fillColor WRITE setFillColor NOTIFY areaColorChanged)
    Q_PROPERTY(QColor lineColor2 READ lineColor2 WRITE setLineColor2 NOTIFY lineColor2Changed)
    Q_PROPERTY(QColor areaColor2 READ areaColor2 WRITE setAreaColor2 NOTIFY areaColor2Changed)
    Q_PROPERTY(bool showFill READ showFill WRITE setShowFill NOTIFY showFillChanged)
    Q_PROPERTY(bool showGrid READ showGrid WRITE setShowGrid NOTIFY showGridChanged)
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)
    Q_PROPERTY(qreal maxValue READ maxValue WRITE setMaxValue NOTIFY maxValueChanged)
    // When set (e.g. "%"), the right axis shows 0..maxValue labels with this suffix.
    Q_PROPERTY(QString axisUnit READ axisUnit WRITE setAxisUnit NOTIFY axisUnitChanged)
    // Label values are interpreted as KiB/s and auto-scaled to MiB/GiB ("…/s" suffix).
    Q_PROPERTY(bool axisBytes READ axisBytes WRITE setAxisBytes NOTIFY axisBytesChanged)
    // When > 0, the bottom axis shows "{windowSeconds} s" .. "0 s" and vertical grid.
    Q_PROPERTY(int windowSeconds READ windowSeconds WRITE setWindowSeconds NOTIFY windowSecondsChanged)

public:
    explicit LineChartItem(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QVariantList series() const { return QVariantList(values_.begin(), values_.end()); }
    void setSeries(const QVariantList &v);
    QVariantList series2() const { return QVariantList(values2_.begin(), values2_.end()); }
    void setSeries2(const QVariantList &v);
    QColor lineColor() const { return lineColor_; }
    void setLineColor(const QColor &c) { if (c != lineColor_) { lineColor_ = c; update(); emit lineColorChanged(); } }
    QColor fillColor() const { return fillColor_; }
    void setFillColor(const QColor &c) { if (c != fillColor_) { fillColor_ = c; update(); emit areaColorChanged(); } }
    QColor lineColor2() const { return lineColor2_; }
    void setLineColor2(const QColor &c) { if (c != lineColor2_) { lineColor2_ = c; update(); emit lineColor2Changed(); } }
    QColor areaColor2() const { return fillColor2_; }
    void setAreaColor2(const QColor &c) { if (c != fillColor2_) { fillColor2_ = c; update(); emit areaColor2Changed(); } }
    bool showFill() const { return showFill_; }
    void setShowFill(bool v) { if (v != showFill_) { showFill_ = v; update(); emit showFillChanged(); } }
    bool showGrid() const { return showGrid_; }
    void setShowGrid(bool v) { if (v != showGrid_) { showGrid_ = v; update(); emit showGridChanged(); } }
    qreal lineWidth() const { return lineWidth_; }
    void setLineWidth(qreal v) { if (v != lineWidth_) { lineWidth_ = v; update(); emit lineWidthChanged(); } }
    qreal maxValue() const { return maxValue_; }
    void setMaxValue(qreal v) { if (v != maxValue_) { maxValue_ = v; update(); emit maxValueChanged(); } }
    QString axisUnit() const { return axisUnit_; }
    void setAxisUnit(const QString &v) { if (v != axisUnit_) { axisUnit_ = v; update(); emit axisUnitChanged(); } }
    bool axisBytes() const { return axisBytes_; }
    void setAxisBytes(bool v) { if (v != axisBytes_) { axisBytes_ = v; update(); emit axisBytesChanged(); } }
    int windowSeconds() const { return windowSeconds_; }
    void setWindowSeconds(int v) { if (v != windowSeconds_) { windowSeconds_ = v; update(); emit windowSecondsChanged(); } }

protected:
    // Render gate. A chart on a hidden page, in a minimized window or while the
    // app is hidden to the tray must not animate or repaint: with the ~30
    // charts in this app the 33 ms animation timer dominated idle CPU.
    void itemChange(ItemChange change, const ItemChangeData &value) override;

signals:
    void seriesChanged();
    void series2Changed();
    void lineColorChanged();
    void areaColorChanged();
    void lineColor2Changed();
    void areaColor2Changed();
    void showFillChanged();
    void showGridChanged();
    void lineWidthChanged();
    void maxValueChanged();
    void axisBytesChanged();
    void axisUnitChanged();
    void windowSecondsChanged();

private slots:
    void stepAnimation();

private:
    static void adopt(const QVariantList &v, QVector<double> &targets, QVector<double> &values);
    bool canRender() const;
    void syncAnimation(); // start/stop the animation timer and repaint, honouring canRender()
    static bool differs(const QVector<double> &values, const QVector<double> &targets);

    QVector<double> values_;    // animated display values
    QVector<double> targets_;   // latest real values
    QVector<double> values2_, targets2_;
    QColor lineColor_{QColor(QStringLiteral("#FF7800"))};
    QColor fillColor_{QColor(255, 120, 0, 40)};
    QColor lineColor2_{QColor(QStringLiteral("#22D3EE"))};
    QColor fillColor2_{QColor(34, 211, 238, 30)};
    bool showFill_ = true, showGrid_ = true;
    qreal lineWidth_ = 2.0, maxValue_ = 0;
    QString axisUnit_;
    bool axisBytes_ = false;
    int windowSeconds_ = 0;
    QTimer animTimer_;
};
