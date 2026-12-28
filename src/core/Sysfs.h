// Tiny helpers for reading /proc and /sys pseudo-files. All fail silently
// (returning empty/nullopt) — sensors may be missing or root-only.
#pragma once

#include <QByteArray>
#include <QFile>
#include <QStringList>
#include <optional>

namespace sysfs {

inline QByteArray read(const QString &path, qint64 maxBytes = 1 << 20) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.read(maxBytes);
}

inline std::optional<double> readNumber(const QString &path) {
    const auto data = read(path, 128);
    if (data.isEmpty()) return std::nullopt;
    bool ok = false;
    const double v = data.trimmed().toDouble(&ok);
    if (!ok) return std::nullopt;
    return v;
}

inline std::optional<qint64> readInt(const QString &path) {
    const auto data = read(path, 128);
    if (data.isEmpty()) return std::nullopt;
    bool ok = false;
    const qint64 v = data.trimmed().toLongLong(&ok);
    if (!ok) return std::nullopt;
    return v;
}

inline QString readText(const QString &path) {
    return QString::fromUtf8(read(path, 4096).trimmed());
}

inline QStringList lines(const QByteArray &data) {
    QStringList out;
    for (const auto &l : data.split('\n'))
        if (!l.trimmed().isEmpty()) out.append(QString::fromUtf8(l));
    return out;
}

} // namespace sysfs
