#pragma once

#include <QDateTime>
#include <QVariantList>
#include <deque>

// Sliding-window time series used for the live charts (default: last 60 s).
class Series {
public:
    void setWindowMs(int ms) { windowMs_ = qMax(1000, ms); }
    void push(qint64 epochMs, double v) {
        pts_.push_back({epochMs, v});
        trim(epochMs);
    }
    void trim(qint64 nowMs) {
        while (!pts_.empty() && nowMs - pts_.front().t > windowMs_)
            pts_.pop_front();
    }
    QVector<double> values() const {
        QVector<double> out;
        out.reserve(int(pts_.size()));
        for (const auto &p : pts_) out.append(p.v);
        return out;
    }
    QVariantList valuesList() const {
        QVariantList out;
        for (const auto &p : pts_) out.append(p.v);
        return out;
    }
    int size() const { return int(pts_.size()); }
    void clear() { pts_.clear(); }
    // Rebuild the window from a stored snapshot, oldest first, so charts keep
    // their shape across restarts instead of starting empty.
    void seed(const QVariantList &values, int stepMs) {
        pts_.clear();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const int n = int(values.size());
        const qint64 gap = qMax(250, stepMs);
        for (int i = 0; i < n; ++i)
            pts_.push_back({now - qint64(n - i) * gap, values.at(i).toDouble()});
        trim(now);
    }

private:
    struct Pt { qint64 t; double v; };
    std::deque<Pt> pts_;
    int windowMs_ = 60000;
};

// Convenience: expose a Series as a Qt property with notify.
#define SERIES_PROPERTY(NAME, GETTER, SIGNAL) \
    Q_PROPERTY(QVariantList NAME READ GETTER NOTIFY SIGNAL)
