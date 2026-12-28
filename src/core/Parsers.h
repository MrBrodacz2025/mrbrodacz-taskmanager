// Pure, allocation-light parsers for /proc and /sys text formats.
// Kept free of QObject/I/O so unit tests can feed them fixture bytes.
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <optional>

namespace parsers {

struct CpuTimes {
    quint64 user = 0, nice = 0, system = 0, idle = 0, iowait = 0,
            irq = 0, softirq = 0, steal = 0, guest = 0, guestNice = 0;
    quint64 total() const { return user + nice + system + idle + iowait + irq + softirq + steal; }
    // guest time is already included in user/nice by the kernel; subtract to avoid double count.
    quint64 busy() const { return total() - idle - iowait - guest - guestNice; }
};

// Line: cpu  2255 34 2290 226256 ...   or   cpu0 ...
inline std::optional<CpuTimes> parseCpuLine(QByteArrayView line) {
    if (!line.startsWith("cpu")) return std::nullopt;
    const auto parts = QByteArray(line).simplified().split(' ');
    if (parts.size() < 5) return std::nullopt;
    CpuTimes t;
    quint64 *fields[] = {&t.user, &t.nice, &t.system, &t.idle, &t.iowait,
                         &t.irq, &t.softirq, &t.steal, &t.guest, &t.guestNice};
    for (int i = 1; i < parts.size() && i - 1 < 10; ++i)
        *fields[i - 1] = parts.at(i).toULongLong();
    return t;
}

struct LoadAvg { double l1 = 0, l5 = 0, l15 = 0; };
inline std::optional<LoadAvg> parseLoadAvg(QByteArrayView line) {
    const auto parts = QByteArray(line).simplified().split(' ');
    if (parts.size() < 3) return std::nullopt;
    return LoadAvg{parts.at(0).toDouble(), parts.at(1).toDouble(), parts.at(2).toDouble()};
}

// /proc/meminfo: "MemTotal:       32767152 kB"
inline QHash<QString, quint64> parseMeminfo(const QByteArray &data) {
    QHash<QString, quint64> out;
    for (const auto &line : data.split('\n')) {
        const int colon = line.indexOf(':');
        if (colon <= 0) continue;
        const auto rest = QByteArray(line.mid(colon + 1)).simplified().split(' ');
        if (rest.isEmpty()) continue;
        quint64 value = rest.at(0).toULongLong();
        if (rest.size() > 1 && rest.at(1) == "kB") value *= 1024;
        out.insert(QString::fromLatin1(line.left(colon).trimmed()), value);
    }
    return out;
}

struct DiskIO {
    quint64 reads = 0, readsMerged = 0, readSectors = 0,
            writes = 0, writesMerged = 0, writeSectors = 0,
            discards = 0, discardSectors = 0,
            inProgress = 0, msBusy = 0, msReading = 0, msWriting = 0;
};
struct DiskStat { QString name; DiskIO io; };

// /proc/diskstats: major minor name f1..f14+ (kernel >= 4.18 has 18+ fields)
inline std::optional<DiskStat> parseDiskstatsLine(QByteArrayView line) {
    const auto parts = QByteArray(line).simplified().split(' ');
    if (parts.size() < 10) return std::nullopt;
    DiskStat d;
    d.name = QString::fromLatin1(parts.at(2));
    const auto n = parts.size();
    const auto at = [&](int i) { return i < n ? parts.at(i).toULongLong() : 0ULL; };
    d.io.reads = at(3); d.io.readsMerged = at(4); d.io.readSectors = at(5);
    d.io.msReading = at(6);
    d.io.writes = at(7); d.io.writesMerged = at(8); d.io.writeSectors = at(9);
    d.io.msWriting = at(10); d.io.inProgress = at(11); d.io.msBusy = at(12);
    if (n >= 17) { d.io.discards = at(14); d.io.discardSectors = at(16); }
    return d;
}

struct NetDev {
    QString name;
    quint64 rxBytes = 0, rxPackets = 0, rxErrs = 0, rxDrop = 0;
    quint64 txBytes = 0, txPackets = 0, txErrs = 0, txDrop = 0;
};

// /proc/net/dev: "  eth0: 123 45 0 0 0 0 0 0 999 88 0 0 0 0 0 0"
inline std::optional<NetDev> parseNetDevLine(QByteArrayView line) {
    const QByteArray l = QByteArray(line).trimmed();
    const int colon = l.indexOf(':');
    if (colon <= 0) return std::nullopt;
    NetDev n;
    n.name = QString::fromLatin1(l.left(colon).trimmed());
    const auto f = QByteArray(l.mid(colon + 1)).simplified().split(' ');
    if (f.size() < 16) return std::nullopt;
    n.rxBytes = f[0].toULongLong(); n.rxPackets = f[1].toULongLong();
    n.rxErrs = f[2].toULongLong(); n.rxDrop = f[3].toULongLong();
    n.txBytes = f[8].toULongLong(); n.txPackets = f[9].toULongLong();
    n.txErrs = f[10].toULongLong(); n.txDrop = f[11].toULongLong();
    return n;
}

struct PidStat {
    int pid = 0;
    QString comm;          // from /proc/pid/stat comm field (parenthesis safe)
    QChar state;
    int ppid = 0, pgrp = 0, session = 0, tty = 0;
    quint64 utime = 0, stime = 0, cutime = 0, cstime = 0;
    quint64 startTime = 0;
    qint64 rssPages = 0;
    int nice = 0, threads = 0, processor = 0;
    quint64 vsize = 0;
};

// comm may contain spaces and parentheses; split from the last ')'.
inline std::optional<PidStat> parsePidStat(const QByteArray &data) {
    const int open = data.indexOf('(');
    const int close = data.lastIndexOf(')');
    if (open < 0 || close <= open) return std::nullopt;
    PidStat s;
    s.pid = QByteArray(data.left(open)).trimmed().toInt();
    s.comm = QString::fromUtf8(data.mid(open + 1, close - open - 1));
    const auto f = data.mid(close + 2).simplified().split(' ');
    if (f.size() < 40) return std::nullopt;
    const auto n = f.size();
    const auto at = [&](int i) { return i < n ? quint64(f.at(i).toLongLong()) : 0ULL; }; // f[N-3] for kernel field N
    s.state = QChar::fromLatin1(f.at(0).at(0));   // field 3
    s.ppid = int(at(1));       // field 4
    s.pgrp = int(at(2));       // field 5
    s.session = int(at(3));    // field 6
    s.tty = int(at(4));        // field 7
    s.utime = at(11);          // field 14
    s.stime = at(12);          // field 15
    s.cutime = at(13);         // field 16
    s.cstime = at(14);         // field 17
    s.nice = int(at(16));      // field 19
    s.threads = int(at(17));   // field 20
    s.startTime = at(19);      // field 22
    s.vsize = at(20);          // field 23
    s.rssPages = qint64(at(21)); // field 24
    s.processor = int(at(36)); // field 39
    return s;
}

inline QHash<QString, quint64> parseKeyValueKb(const QByteArray &data) {
    return parseMeminfo(data); // same shape: "Key:  <value> kB"
}

// /proc/pid/io: "read_bytes: 123456"
inline QHash<QString, quint64> parsePidIo(const QByteArray &data) {
    QHash<QString, quint64> out;
    for (const auto &line : data.split('\n')) {
        const int colon = line.indexOf(':');
        if (colon <= 0) continue;
        out.insert(QString::fromLatin1(line.left(colon).trimmed()),
                   QByteArray(line.mid(colon + 1)).trimmed().toULongLong());
    }
    return out;
}

// /proc/pid/environ: NUL separated KEY=VALUE
inline QHash<QString, QString> parseEnviron(const QByteArray &data) {
    QHash<QString, QString> out;
    for (const auto &entry : data.split('\0')) {
        const int eq = entry.indexOf('=');
        if (eq > 0)
            out.insert(QString::fromLatin1(entry.left(eq)),
                       QString::fromUtf8(entry.mid(eq + 1)));
    }
    return out;
}

// Minimal KEY=VALUE parser for XDG desktop files (first section only, no expansions).
inline QHash<QString, QString> parseDesktopKeys(const QByteArray &data, const QStringList &wanted) {
    QHash<QString, QString> out;
    bool inMain = false;
    for (const auto &raw : data.split('\n')) {
        const auto line = QByteArray(raw).trimmed();
        if (line.startsWith('[')) { inMain = line == "[Desktop Entry]"; continue; }
        if (!inMain) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const auto key = QString::fromUtf8(line.left(eq));
        if (wanted.contains(key))
            out.insert(key, QString::fromUtf8(line.mid(eq + 1)).trimmed());
    }
    return out;
}

// journalctl -o json line
inline std::optional<QJsonObject> parseJournalJson(const QByteArray &line) {
    if (line.trimmed().isEmpty()) return std::nullopt;
    const auto doc = QJsonDocument::fromJson(line);
    if (!doc.isObject()) return std::nullopt;
    return doc.object();
}

// CPU affinity mask <-> list of cpu ids
inline QList<int> maskToCpuList(quint64 mask) {
    QList<int> out;
    for (int i = 0; i < 64; ++i)
        if (mask & (1ULL << i)) out.append(i);
    return out;
}

inline QString formatBytes(quint64 bytes, bool binary = true, int precision = 1) {
    static const char *si[] = {"B", "kB", "MB", "GB", "TB", "PB"};
    static const char *bi[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
    const qreal base = binary ? 1024.0 : 1000.0;
    int unit = 0;
    qreal v = qreal(bytes);
    while (v >= base && unit < 5) { v /= base; ++unit; }
    return QString::number(v, 'f', unit == 0 ? 0 : precision)
           + QChar(0x00A0) + QString::fromLatin1(binary ? bi[unit] : si[unit]);
}

} // namespace parsers
