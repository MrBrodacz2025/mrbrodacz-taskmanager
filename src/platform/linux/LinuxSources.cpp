#include "LinuxSources.h"

#include "core/DBusRows.h"
#include "core/Parsers.h"
#include "core/Sysfs.h"

#include <QDir>
#include <QHash>
#include <QSet>

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMutex>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThread>
#include <QVariant>

#include <sys/statvfs.h>

#include <cerrno>
#include <pwd.h>
#include <sched.h>
#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>

#include <memory>

namespace platform {

bool LinuxCpuSource::readLoad(CpuLoadSample &out) {
    const QByteArray stat = sysfs::read(QStringLiteral("/proc/stat"));
    if (stat.isEmpty()) return false;

    bool haveAggregate = false;
    for (const QByteArray &line : stat.split('\n')) {
        const auto t = parsers::parseCpuLine(QByteArrayView(line));
        if (!t) continue;
        // "cpu  …" is the aggregate, "cpuN …" is logical CPU N. The index comes out
        // of the name so a backend that numbers differently still fills the vector.
        const QString key = QString::fromLatin1(line.mid(3, line.indexOf(' ') - 3));
        if (key.isEmpty()) {
            out.aggregate = *t;
            haveAggregate = true;
            continue;
        }
        bool ok = false;
        const int index = key.toInt(&ok);
        if (!ok || index < 0) continue;
        if (out.cores.size() <= index) out.cores.resize(index + 1);
        out.cores[index] = *t;
    }
    return haveAggregate;
}

bool LinuxCpuSource::readLoadAverage(LoadAverage &out) {
    const auto la = parsers::parseLoadAvg(QByteArrayView(sysfs::read(QStringLiteral("/proc/loadavg"))));
    if (!la) return false;
    out.l1 = la->l1;
    out.l5 = la->l5;
    out.l15 = la->l15;
    return true;
}

QVector<std::optional<CoreClocks>> LinuxCpuSource::readClocks() {
    const QDir cpuDir(QStringLiteral("/sys/devices/system/cpu"));
    QVector<std::optional<CoreClocks>> clocks;
    for (const QString &name : cpuDir.entryList({QStringLiteral("cpu[0-9]*"),
                                                 QStringLiteral("cpu[0-9][0-9]*")},
                                                QDir::Dirs)) {
        bool ok = false;
        const int index = name.mid(3).toInt(&ok);
        if (!ok || index < 0) continue;
        if (clocks.size() <= index) clocks.resize(index + 1);

        const QString base = cpuDir.filePath(name) + QStringLiteral("/cpufreq/");
        CoreClocks clocksForCore;
        // scaling_cur_freq is what the scheduler is allowed to use; some drivers only
        // ever publish cpuinfo_cur_freq, which is the measured value.
        if (const auto khz = sysfs::readNumber(base + QStringLiteral("scaling_cur_freq")))
            clocksForCore.currentMHz = *khz / 1000.0;
        else if (const auto khz = sysfs::readNumber(base + QStringLiteral("cpuinfo_cur_freq")))
            clocksForCore.currentMHz = *khz / 1000.0;
        if (const auto khz = sysfs::readNumber(base + QStringLiteral("cpuinfo_max_freq")))
            clocksForCore.maxMHz = *khz / 1000.0;
        clocks[index] = clocksForCore;
    }
    return clocks;
}

CpuIdentity LinuxCpuSource::identity() {
    if (identityRead_) return cachedIdentity_;
    identityRead_ = true;

    QString flags;
    for (const auto &line : sysfs::lines(sysfs::read(QStringLiteral("/proc/cpuinfo")))) {
        if (cachedIdentity_.model.isEmpty() && line.startsWith(QStringLiteral("model name")))
            cachedIdentity_.model = line.section(QLatin1Char(':'), 1).trimmed();
        if (flags.isEmpty() && line.startsWith(QStringLiteral("flags"))) flags = line;
        if (!cachedIdentity_.model.isEmpty() && !flags.isEmpty()) break;
    }
    cachedIdentity_.virtualization =
        flags.contains(QStringLiteral(" vmx ")) || flags.contains(QStringLiteral(" svm "));

    // SMT threads per core from cpu0's sibling list, which arrives as "0,8" or "0-7".
    const QString siblings =
        sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/topology/thread_siblings_list"));
    int perCore = 0;
    for (const QString &part : siblings.split(QLatin1Char(','))) {
        const auto range = part.split(QLatin1Char('-'));
        perCore += range.size() == 2 ? range.at(1).toInt() - range.at(0).toInt() + 1 : 1;
    }
    cachedIdentity_.threadsPerCore = perCore < 1 ? 1 : perCore;

    const QString l3 =
        sysfs::readText(QStringLiteral("/sys/devices/system/cpu/cpu0/cache/index3/size"));
    bool ok = false;
    int kib = 0;
    if (l3.endsWith(QLatin1Char('K'))) kib = l3.chopped(1).toInt(&ok);
    else if (l3.endsWith(QLatin1Char('M'))) kib = l3.chopped(1).toInt(&ok) * 1024;
    if (ok && kib > 0) cachedIdentity_.l3KiB = kib;

    cachedIdentity_.baseMHz =
        sysfs::readNumber(QStringLiteral("/sys/devices/system/cpu/cpu0/cpufreq/base_frequency"))
            .value_or(0) /
        1000.0;

    return cachedIdentity_;
}

bool LinuxMemorySource::readCounters(MemoryCounters &out) {
    const auto info = parsers::parseMeminfo(sysfs::read(QStringLiteral("/proc/meminfo")));
    if (info.isEmpty()) return false;

    auto pick = [&info](const QString &key) -> std::optional<quint64> {
        const auto it = info.constFind(key);
        return it == info.constEnd() ? std::nullopt : std::optional<quint64>(*it);
    };

    out.total = pick(QStringLiteral("MemTotal"));
    out.available = pick(QStringLiteral("MemAvailable"));
    // Page cache only counts when the kernel separates it from reclaimable slab.
    if (info.contains(QStringLiteral("Cached")) || info.contains(QStringLiteral("SReclaimable")))
        out.cached = info.value(QStringLiteral("Cached")) + info.value(QStringLiteral("SReclaimable"));
    out.buffers = pick(QStringLiteral("Buffers"));
    out.shared = pick(QStringLiteral("Shmem"));
    out.swapTotal = pick(QStringLiteral("SwapTotal"));
    out.swapFree = pick(QStringLiteral("SwapFree"));
    return out.total.has_value();
}

CompressedSwap LinuxMemorySource::readCompressedSwap() {
    CompressedSwap swap;
    const quint64 total = sysfs::readText(QStringLiteral("/sys/block/zram0/disksize")).toULongLong();
    if (total == 0) return swap;

    swap.present = true;
    swap.totalBytes = total;
    // mm_stat: orig_data_size compr_data_size same_merged mem_used_total …
    const auto columns =
        sysfs::readText(QStringLiteral("/sys/block/zram0/mm_stat")).simplified().split(QLatin1Char(' '));
    if (columns.size() >= 4) swap.usedBytes = columns.at(3).toULongLong();
    return swap;
}

QVector<DiskCounters> LinuxDiskSource::readCounters() {
    const QByteArray data = sysfs::read(QStringLiteral("/proc/diskstats"));
    if (data.isEmpty()) return {};

    // Whole devices only: /proc/diskstats also lists partitions, and summing both
    // would count every byte twice.
    const QDir sysBlock(QStringLiteral("/sys/block"));
    QSet<QString> physical;
    for (const QString &d : sysBlock.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        physical.insert(d);

    QVector<DiskCounters> out;
    for (const QByteArray &raw : data.split('\n')) {
        const auto d = parsers::parseDiskstatsLine(QByteArrayView(raw));
        if (!d || !physical.contains(d->name)) continue;
        DiskCounters c;
        c.name = d->name;
        c.readSectors = d->io.readSectors;
        c.writeSectors = d->io.writeSectors;
        c.msBusy = d->io.msBusy;
        out.append(c);
    }
    return out;
}

DiskIdentity LinuxDiskSource::identity(const QString &name) {
    if (auto cached = identities_.find(name); cached != identities_.end()) return cached.value();
    const DiskIdentity fresh = readIdentity(name);
    identities_.insert(name, fresh);
    return fresh;
}

DiskIdentity LinuxDiskSource::readIdentity(const QString &name) {
    const QDir sysBlock(QStringLiteral("/sys/block"));
    const QString device = sysBlock.filePath(name);

    DiskIdentity id;
    id.name = name;
    id.model = sysfs::readText(device + QStringLiteral("/device/model"));
    // The kernel encodes the bus in the device name, which is the only hint there is
    // without a privileged ATA passthrough.
    if (name.startsWith(QStringLiteral("nvme"))) id.typeName = QStringLiteral("NVMe");
    else if (name.startsWith(QStringLiteral("mmcblk"))) id.typeName = QStringLiteral("MMC");
    else id.typeName = QStringLiteral("SATA");
    id.rotational = sysfs::readText(device + QStringLiteral("/queue/rotational")) == QLatin1String("1");
    id.sizeBytes = sysfs::readText(device + QStringLiteral("/size")).toULongLong() * 512;

    for (const QString &line : sysfs::lines(sysfs::read(QStringLiteral("/proc/mounts")))) {
        const auto fields = line.split(QLatin1Char(' '));
        if (fields.size() >= 2 && fields.at(0).startsWith(QStringLiteral("/dev/") + name))
            id.mounts.append(fields.at(1));
    }

    // Drive temperature via its hwmon node (NVMe; absent on most SATA disks).
    const QDir hwmon(device + QStringLiteral("/hwmon"));
    for (const QString &hm : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool ok = false;
        const int milli = sysfs::readText(hwmon.filePath(hm) + QStringLiteral("/temp1_input")).toInt(&ok);
        if (ok && milli > 0 && milli < 200000) {
            id.tempC = milli / 1000.0;
            break;
        }
    }
    return id;
}

std::optional<quint64> LinuxDiskSource::usedBytesFor(const QString &mountPoint) {
    struct statvfs st {};
    if (statvfs(mountPoint.toLocal8Bit().constData(), &st) != 0 || st.f_blocks == 0)
        return std::nullopt;
    return (st.f_blocks - st.f_bfree) * quint64(st.f_frsize);
}

QVector<UserFilesystem> LinuxDiskSource::userFilesystems() {
    // Only real user-visible filesystems: no squash images, no tmpfs of the OS.
    static const QSet<QString> ephemeral = {QStringLiteral("squashfs"), QStringLiteral("tmpfs"),
                                            QStringLiteral("devtmpfs"), QStringLiteral("overlay")};
    QVector<UserFilesystem> out;
    for (const auto &fs : QStorageInfo::mountedVolumes()) {
        if (!fs.isValid() || fs.isReadOnly() || fs.bytesTotal() <= 0) continue;
        if (ephemeral.contains(QString::fromUtf8(fs.fileSystemType()))) continue;
        const QString path = fs.rootPath();
        if (!path.startsWith(QLatin1Char('/')) || path.contains(QLatin1String("/snap/"))) continue;
        out.append(UserFilesystem{path, quint64(fs.bytesTotal()), quint64(fs.bytesAvailable())});
    }
    return out;
}

namespace {

// NetworkManager answers one Properties.Get per call; that is deliberate. GetAll has
// a demarshalling pitfall with the variant map, and these paths are hit from the
// refresh tick, so the few properties actually shown are cheaper to name.
QVariant nmProp(const QString &path, const QString &iface, const QString &name) {
    QDBusMessage req = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.NetworkManager"), path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    req.setArguments({iface, name});
    const QDBusMessage rep = QDBusConnection::systemBus().call(req, QDBus::NoBlock);
    if (rep.type() != QDBusMessage::ReplyMessage || rep.arguments().isEmpty())
        return {};
    return rep.arguments().first().value<QDBusVariant>().variant();
}

QList<QDBusObjectPath> nmPaths(const QVariant &v) {
    QList<QDBusObjectPath> out;
    if (!v.canConvert<QVariantList>()) return out;
    for (const QVariant &e : v.value<QVariantList>())
        if (e.canConvert<QDBusObjectPath>()) out.append(qvariant_cast<QDBusObjectPath>(e));
    return out;
}

QString nmSsid(const QByteArray &raw) {
    return raw.isEmpty() ? QString() : QString::fromUtf8(raw).trimmed();
}

// Best-effort Wi-Fi details over NetworkManager (no root). Empty when NM is
// absent or nothing is connected — the UI then honestly shows "—".
QVariantMap nmWifiInfo() {
    static QElapsedTimer ttl;
    static QVariantMap cache;
    if (ttl.isValid() && ttl.elapsed() < 5000) return cache; // refresh at most every 5 s
    ttl.start();

    QVariantMap out;
    const QString svc = QStringLiteral("org.freedesktop.NetworkManager");
    if (!QDBusConnection::systemBus().isConnected()) return cache = out;

    const auto acs = nmPaths(nmProp(QStringLiteral("/org/freedesktop/NetworkManager"),
                                    svc, QStringLiteral("ActiveConnections")));
    for (const QDBusObjectPath &ac : acs) {
        const QString active = svc + QStringLiteral(".Connection.Active");
        if (nmProp(ac.path(), active, QStringLiteral("Type")).toString()
                != QLatin1String("802-11-wireless"))
            continue;
        for (const QDBusObjectPath &dev : nmPaths(nmProp(ac.path(), active, QStringLiteral("Devices")))) {
            const QString ifaceName = nmProp(dev.path(), svc + QStringLiteral(".Device"),
                                             QStringLiteral("Interface")).toString();
            if (ifaceName.isEmpty()) continue;
            QVariantMap info;
            info[QStringLiteral("ssid")] = nmSsid(qvariant_cast<QByteArray>(
                nmProp(dev.path(), svc + QStringLiteral(".Device.Wireless"), QStringLiteral("SSID"))));
            const auto aps = nmPaths(nmProp(dev.path(), svc + QStringLiteral(".Device.Wireless"),
                                            QStringLiteral("AccessPoints")));
            if (!aps.isEmpty()) {
                const QString ap = aps.first().path();
                const QString apIface = svc + QStringLiteral(".AccessPoint");
                info[QStringLiteral("freqMhz")] = nmProp(ap, apIface, QStringLiteral("Frequency")).toUInt();
                info[QStringLiteral("strength")] = nmProp(ap, apIface, QStringLiteral("Strength")).toUInt();
            }
            out.insert(ifaceName, info);
        }
    }
    return cache = out;
}

} // namespace

QVector<NetInterface> LinuxNetSource::readInterfaces() {
    const QByteArray data = sysfs::read(QStringLiteral("/proc/net/dev"));
    if (data.isEmpty()) return {};

    QVector<NetInterface> out;
    QVariantMap wifiInfo;
    bool wifiInfoRead = false;

    for (const QByteArray &raw : data.split('\n')) {
        const auto n = parsers::parseNetDevLine(QByteArrayView(raw));
        // Loopback is dropped here rather than in the collector: "lo" is a Linux device
        // name, and every backend has some interface that only counts its own traffic.
        if (!n || n->name == QLatin1String("lo")) continue;

        const QString sys = QStringLiteral("/sys/class/net/") + n->name + QLatin1Char('/');
        NetInterface i;
        i.name = n->name;
        i.rxBytes = n->rxBytes;
        i.txBytes = n->txBytes;
        i.wireless = QDir(sys + QStringLiteral("wireless")).exists()
                     || QFile::exists(sys + QStringLiteral("phy80211"));
        i.state = sysfs::readText(sys + QStringLiteral("operstate"));
        i.speedMbps = sysfs::readNumber(sys + QStringLiteral("speed"));

        if (i.wireless) {
            // The NetworkManager round trip is paid once per tick at most, and not at
            // all on a machine with no wireless card.
            if (!wifiInfoRead) { wifiInfo = nmWifiInfo(); wifiInfoRead = true; }
            const QVariantMap nm = wifiInfo.value(i.name).toMap();
            if (!nm.isEmpty()) {
                WifiAssociation a;
                a.ssid = nm.value(QStringLiteral("ssid")).toString();
                if (nm.contains(QStringLiteral("freqMhz")))
                    a.freqMhz = nm.value(QStringLiteral("freqMhz")).toUInt();
                if (nm.contains(QStringLiteral("strength")))
                    a.strength = nm.value(QStringLiteral("strength")).toUInt();
                i.association = a;
            }
            // Legacy link quality from /proc/net/wireless ("wlan0  65  -47  40"), still
            // the only in-kernel signal reading that needs no privilege.
            static const QString wireless = QStringLiteral("/proc/net/wireless");
            for (const QString &l : sysfs::lines(sysfs::read(wireless))) {
                if (l.startsWith(i.name)) {
                    const auto f = l.simplified().split(QLatin1Char(' '));
                    if (f.size() >= 3) {
                        auto num = [](QString s) { s.remove(QLatin1Char('.')); return s.toInt(); };
                        i.linkQuality = num(f.at(1));
                        i.signalDbm = num(f.at(2));
                    }
                    break;
                }
            }
        }
        out.append(i);
    }
    return out;
}

namespace {

// The kernel names a sensor after its driver, never after what it measures, so the
// friendly string has to be derived here rather than in the UI.
QString humanLabel(const QString &hwmonName, const QString &labelFile, const QString &type) {
    QString base = labelFile;
    if (base.isEmpty()) {
        if (hwmonName == QLatin1String("k10temp")) base = type == QLatin1String("Tctl") ? QStringLiteral("CPU (Tctl)") : QStringLiteral("CPU (%1)").arg(type);
        else if (hwmonName == QLatin1String("coretemp")) base = QStringLiteral("CPU %1").arg(type);
        else if (hwmonName == QLatin1String("nvme")) base = QStringLiteral("NVMe");
        else if (hwmonName == QLatin1String("amdgpu") || hwmonName == QLatin1String("radeon")) base = QStringLiteral("GPU (%1)").arg(type.isEmpty() ? QStringLiteral("edge") : type);
        else if (hwmonName == QLatin1String("nvidia")) base = QStringLiteral("GPU");
        else base = hwmonName.isEmpty() ? type : QStringLiteral("%1 %2").arg(hwmonName, type);
    }
    return base;
}

QString sensorKind(const QString &hwmonName) {
    if (hwmonName == QLatin1String("k10temp") || hwmonName == QLatin1String("coretemp") ||
        hwmonName == QLatin1String("zenpower")) return QStringLiteral("cpu");
    if (hwmonName == QLatin1String("nvidia") || hwmonName == QLatin1String("amdgpu") ||
        hwmonName == QLatin1String("radeon") || hwmonName == QLatin1String("i915") ||
        hwmonName == QLatin1String("xe")) return QStringLiteral("gpu");
    if (hwmonName == QLatin1String("nvme")) return QStringLiteral("drive");
    if (hwmonName.contains(QLatin1String("80211")) || hwmonName.contains(QLatin1String("phy")) ||
        hwmonName == QLatin1String("mt7921_phy0")) return QStringLiteral("wifi");
    if (hwmonName.startsWith(QLatin1String("r8169")) || hwmonName.startsWith(QLatin1String("ixgbe")) ||
        hwmonName.startsWith(QLatin1String("igc"))) return QStringLiteral("nic");
    return QStringLiteral("motherboard");
}

} // namespace

QVector<TemperatureReading> LinuxSensorSource::readTemperatures() {
    QVector<TemperatureReading> out;
    const QDir hwmon(QStringLiteral("/sys/class/hwmon"));

    for (const QString &dir : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = hwmon.filePath(dir);
        const QString name = sysfs::readText(base + QStringLiteral("/name"));
        const QDir d(base);
        for (const QString &f : d.entryList({QStringLiteral("temp*_input")}, QDir::Files)) {
            const auto v = sysfs::readNumber(base + QLatin1Char('/') + f);
            if (!v) continue;
            const QString idx = QString(f).remove(QLatin1String("temp")).remove(QLatin1String("_input"));
            const QString label = sysfs::readText(base + QStringLiteral("/temp") + idx + QStringLiteral("_label"));
            TemperatureReading t;
            // "chip/file" is the identity the collector keys its min/max on, so it has to
            // survive a reboot of the enumeration order — which it does, because both
            // halves come from the driver rather than from the hwmonN index.
            t.id = QStringLiteral("%1/%2").arg(name, f);
            t.chip = name;
            t.label = humanLabel(name, label, idx);
            t.kind = sensorKind(name);
            t.valueC = *v / 1000.0;
            out.append(t);
        }
    }

    // thermal_zone fallback for boards without hwmon exposure
    if (out.isEmpty()) {
        const QDir tz(QStringLiteral("/sys/class/thermal"));
        for (const QString &dir : tz.entryList({QStringLiteral("thermal_zone*")}, QDir::Dirs)) {
            const auto v = sysfs::readNumber(tz.filePath(dir) + QStringLiteral("/temp"));
            if (!v) continue;
            const QString type = sysfs::readText(tz.filePath(dir) + QStringLiteral("/type"));
            TemperatureReading t;
            t.id = dir;
            t.chip = type;
            t.label = type;
            t.kind = type.contains(QLatin1String("cpu")) ? QStringLiteral("cpu") : QStringLiteral("motherboard");
            t.valueC = *v / 1000.0;
            out.append(t);
        }
    }
    return out;
}

QVector<FanReading> LinuxSensorSource::readFans() {
    QVector<FanReading> out;
    const QDir hwmon(QStringLiteral("/sys/class/hwmon"));
    for (const QString &dir : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = hwmon.filePath(dir);
        const QString name = sysfs::readText(base + QStringLiteral("/name"));
        const QDir d(base);
        for (const QString &f : d.entryList({QStringLiteral("fan*_input")}, QDir::Files)) {
            const auto v = sysfs::readNumber(base + QLatin1Char('/') + f);
            if (!v || *v <= 0) continue;
            const QString idx = QString(f).remove(QLatin1String("fan")).remove(QLatin1String("_input"));
            FanReading fan;
            fan.id = QStringLiteral("%1/%2").arg(name, f);
            fan.chip = name;
            fan.label = QStringLiteral("Fan %1").arg(idx);
            fan.rpm = *v;
            out.append(fan);
        }
    }
    return out;
}

CpuPower LinuxSensorSource::readCpuPower() {
    CpuPower power;
    bool meterExists = false;   // a powercap/energy node is present…
    bool meterReadable = false; // …and we could actually read it
    const QDir pc(QStringLiteral("/sys/class/powercap"));
    static const QRegularExpression re(QStringLiteral("^intel-rapl:\\d$|^amd_energy\\d$|^package-\\d$"));
    for (const QString &dir : pc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!re.match(dir).hasMatch()) continue;
        const QString energyPath = pc.filePath(dir) + QStringLiteral("/energy_uj");
        if (QFileInfo::exists(energyPath)) {
            meterExists = true;
            QFile ef(energyPath);
            if (ef.open(QIODevice::ReadOnly)) meterReadable = true; // permission ok
        }
        if (const auto prev = sysfs::readNumber(energyPath)) { // instantaneous watt meters
            const auto in = sysfs::readNumber(pc.filePath(dir) + QStringLiteral("/power_uw"));
            if (in && (!power.watts || *in / 1e6 > *power.watts)) power.watts = *in / 1e6;
        }
    }
    // k10temp shows power on some boards
    const QDir hwmon(QStringLiteral("/sys/class/hwmon"));
    for (const QString &dir : hwmon.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (sysfs::readText(hwmon.filePath(dir) + QStringLiteral("/name")) != QLatin1String("k10temp")) continue;
        if (const auto p = sysfs::readNumber(hwmon.filePath(dir) + QStringLiteral("/power1_average")))
            if (!power.watts || *p / 1000.0 > *power.watts) power.watts = *p / 1000.0;
    }
    power.meterPresent = meterExists;
    power.meterReadable = meterReadable;
    return power;
}

std::optional<qint64> LinuxSystemSource::uptimeSeconds() {
    const QByteArray up = sysfs::read(QStringLiteral("/proc/uptime"));
    if (up.isEmpty()) return std::nullopt;
    return qint64(up.split(' ').value(0).toDouble());
}

std::optional<int> LinuxSystemSource::runningProcesses() {
    const QDir proc(QStringLiteral("/proc"));
    if (!proc.exists()) return std::nullopt;
    int n = 0;
    for (const QString &e : proc.entryList(QDir::Dirs))
        if (!e.isEmpty() && e.front().isDigit()) ++n;
    return n;
}

QStringList LinuxGpuSource::nvmlCandidates() {
    // The soname first so it resolves through the loader, then the two paths a driver
    // installed outside the search path ends up at: Fedora's and Debian's.
    return {QStringLiteral("libnvidia-ml.so.1"),
            QStringLiteral("/usr/lib64/nvidia/libnvidia-ml.so.1"),
            QStringLiteral("/usr/lib/x86_64-linux-gnu/libnvidia-ml.so.1")};
}

std::optional<QString> LinuxGpuSource::nvidiaDriverVersion() {
    // /proc/driver/nvidia is written by the kernel module itself, so it answers even when
    // the userspace NVML does not match the loaded driver. The version is taken as the
    // first dotted token because the sentence around it differs between the proprietary
    // ("Kernel Module 580.196.07") and the open ("Open Kernel Module for x86_64 580.196.07")
    // flavour of the same driver.
    static const QRegularExpression re(QStringLiteral("(\\d{3,4}\\.\\d+\\.\\d+)"));
    const QString info = sysfs::readText(QStringLiteral("/proc/driver/nvidia/version"));
    const auto m = re.match(info);
    if (!m.hasMatch()) return std::nullopt;
    return m.captured(1);
}

QString LinuxGpuSource::slotName(const QString &slot) {
    if (slotNames_.contains(slot)) return slotNames_.value(slot);
    QString out;
    QProcess p;
    p.start(QStringLiteral("lspci"), {QStringLiteral("-s"), slot});
    if (p.waitForFinished(1500)) {
        const QString line = QString::fromUtf8(p.readAllStandardOutput());
        // The address is the only text before the first ": ", and lspci prints it with or
        // without the PCI domain depending on how it was asked, so the separator is matched
        // instead of the slot.
        const int colon = line.indexOf(QLatin1String(": "));
        if (colon > 0) out = line.mid(colon + 2).trimmed();
    }
    slotNames_.insert(slot, out);
    return out;
}

QVector<GpuCard> LinuxGpuSource::probeCards() {
    QVector<GpuCard> out;
    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const QString &card : drm.entryList({QStringLiteral("card[0-9]")}, QDir::Dirs)) {
        const QString devPath = drm.filePath(card) + QStringLiteral("/device");
        const QString vendor = sysfs::readText(devPath + QStringLiteral("/vendor"));
        const QString slotBase = QFileInfo(devPath).symLinkTarget().isEmpty()
            ? QFileInfo(devPath + QStringLiteral("/..")).fileName()
            : QFileInfo(devPath).symLinkTarget();
        QString slot = QFileInfo(slotBase).fileName();
        if (slot.startsWith(QStringLiteral("../"))) slot = slot.mid(3);

        GpuCard c;
        // The kernel gives a PCI vendor id; the UI groups and picks a primary by name.
        if (vendor == QLatin1String("0x1002")) c.vendor = QStringLiteral("amd");
        else if (vendor == QLatin1String("0x8086")) c.vendor = QStringLiteral("intel");
        else if (vendor == QLatin1String("0x10de")) c.vendor = QStringLiteral("nvidia");
        else continue;

        c.card = card;
        c.pciSlot = slot;
        c.name = slotName(slot);
        c.backend = QStringLiteral("sysfs");

        if (c.vendor == QLatin1String("amd")) {
            c.backend = QStringLiteral("amdgpu sysfs");
            if (const auto b = sysfs::readNumber(devPath + QStringLiteral("/gpu_busy_percent"))) c.utilization = *b;
            if (const auto v = sysfs::readNumber(devPath + QStringLiteral("/mem_info_vram_used"))) c.vramUsed = *v;
            if (const auto v = sysfs::readNumber(devPath + QStringLiteral("/mem_info_vram_total"))) c.vramTotal = *v;
            // The version node only exists if the driver bound, which is the test.
            if (sysfs::readNumber(QStringLiteral("/sys/module/amdgpu/version"))) c.driver = QStringLiteral("amdgpu");
            // hwmon side: temps, clocks, power
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const QString &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                if (sysfs::readText(hmDir.filePath(h) + QStringLiteral("/name")) != QLatin1String("amdgpu")) continue;
                const QString base = hmDir.filePath(h);
                for (const QString &f : QDir(base).entryList({QStringLiteral("temp*_input")}, QDir::Files)) {
                    const auto t = sysfs::readNumber(base + QLatin1Char('/') + f);
                    // The first readable channel wins: on amdgpu that is edge, and the
                    // ones after it are hotspot and memory, which the page labels apart.
                    if (t) { c.temperatureC = *t / 1000.0; break; }
                }
                for (const QString &f : QDir(base).entryList({QStringLiteral("freq1_input"), QStringLiteral("freq2_input")}, QDir::Files)) {
                    const auto clk = sysfs::readNumber(base + QLatin1Char('/') + f);
                    if (clk && f.startsWith(QLatin1String("freq1"))) c.gpuClock = *clk;
                    if (clk && f.startsWith(QLatin1String("freq2"))) c.memClock = *clk;
                }
                if (const auto p = sysfs::readNumber(base + QStringLiteral("/power1_average"))) c.powerWatts = *p / 1000.0;
            }
        } else if (c.vendor == QLatin1String("intel")) {
            c.backend = QStringLiteral("i915/xe sysfs");
            for (const QString &p : {devPath + QStringLiteral("/gt/gt0/gt_cur_freq_mhz"),
                                     devPath + QStringLiteral("/gt_cur_freq_mhz")})
                if (const auto f = sysfs::readNumber(p)) { c.gpuClock = *f; break; }
            for (const QString &p : {devPath + QStringLiteral("/gt/gt0/gt_max_freq_mhz"),
                                     devPath + QStringLiteral("/gt_max_freq_mhz")})
                if (const auto f = sysfs::readNumber(p)) { c.maxClock = *f; break; }
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const QString &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const auto t = sysfs::readNumber(hmDir.filePath(h) + QStringLiteral("/temp1_input"));
                if (t) { c.temperatureC = *t / 1000.0; break; }
            }
        } else if (c.vendor == QLatin1String("nvidia")) {
            if (const auto drv = nvidiaDriverVersion()) c.driver = *drv;
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const QString &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const auto t = sysfs::readNumber(hmDir.filePath(h) + QStringLiteral("/temp1_input"));
                if (t) { c.temperatureC = *t / 1000.0; break; }
            }
        }

        out.append(c);
    }
    return out;
}

namespace {

// uid -> login name. An id with no passwd entry is shown as its number, which is what
// happens to processes started by a container user that does not exist on the host.
QString accountName(uid_t uid) {
    static QMutex m;
    static QHash<uid_t, QString> cache;
    QMutexLocker lock(&m);
    if (cache.contains(uid)) return cache.value(uid);
    QString name;
    struct passwd pw {};
    char buf[4096];
    struct passwd *res = nullptr;
    if (getpwuid_r(uid, &pw, buf, sizeof(buf), &res) == 0 && res)
        name = QString::fromLocal8Bit(pw.pw_name);
    else
        name = QString::number(uid);
    cache.insert(uid, name);
    return name;
}

// The kernel's mask is a set of logical cpu numbers; the page shows a range list.
QString formatAffinity(const cpu_set_t &set) {
    QString out;
    int runStart = -1;
    const int n = CPU_SETSIZE;
    for (int i = 0; i <= n; ++i) {
        const bool on = i < n && CPU_ISSET(i, &set);
        if (on && runStart < 0) runStart = i;
        if (!on && runStart >= 0) {
            if (!out.isEmpty()) out += QLatin1Char(',');
            out += i - runStart == 1 ? QString::number(runStart)
                                     : QStringLiteral("%1-%2").arg(runStart).arg(i - 1);
            runStart = -1;
        }
    }
    return out;
}

QList<int> parseCpuList(const QString &spec) {
    QList<int> out;
    for (const auto &part : spec.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const auto range = part.trimmed().split(QLatin1Char('-'));
        if (range.size() == 2)
            for (int i = range.at(0).toInt(); i <= range.at(1).toInt(); ++i) out.append(i);
        else if (range.size() == 1 && !range.at(0).trimmed().isEmpty())
            out.append(range.at(0).trimmed().toInt());
    }
    return out;
}

} // namespace

ProcessTableSample LinuxProcessSource::readTable() {
    ProcessTableSample out;

    // The units the counters are counted in. Without them a tick total cannot become a
    // percentage and a page count cannot become bytes.
    const long ticks = sysconf(_SC_CLK_TCK);
    out.ticksPerSecond = ticks > 0 ? ticks : 100;
    const long ps = sysconf(_SC_PAGESIZE);
    out.pageSizeKb = ps > 0 ? ps / 1024 : 4;
    out.memoryTotalKb = parsers::parseMeminfo(sysfs::read(QStringLiteral("/proc/meminfo")))
                            .value(QStringLiteral("MemTotal")) / 1024;

    // Aggregate CPU delta for percentage normalization.
    for (const auto &line : sysfs::read(QStringLiteral("/proc/stat")).split('\n')) {
        if (const auto t = parsers::parseCpuLine(QByteArrayView(line)); t && line.startsWith("cpu ")) {
            out.totalCpuTicks = t->total();
            break;
        }
    }
    out.uptimeSeconds = sysfs::read(QStringLiteral("/proc/uptime")).split(' ').value(0).toDouble();

    const QDir proc(QStringLiteral("/proc"));
    for (const auto &entry : proc.entryList(QDir::Dirs)) {
        if (!entry.front().isDigit()) continue;
        const int pid = entry.toInt();
        if (pid <= 0) continue;
        const QString base = proc.filePath(entry);

        const auto st = parsers::parsePidStat(sysfs::read(base + QStringLiteral("/stat")));
        if (!st) continue; // exited between the directory listing and the read

        ProcessSample p;
        p.pid = pid;
        p.ppid = st->ppid;
        p.uid = QFileInfo(base).ownerId();
        p.user = accountName(p.uid);
        p.nice = st->nice;
        p.threads = st->threads;
        p.comm = st->comm;
        p.state = st->state.toLatin1();
        p.cpuTicks = st->utime + st->stime;
        p.startTimeTicks = st->startTime;
        p.rssPages = st->rssPages;
        p.vsizeBytes = st->vsize;
        // Empty for a kernel thread, whose exe link the kernel never fills in; the label
        // the table gives it is the collector's choice, not this read's.
        p.exe = QFileInfo(base + QStringLiteral("/exe")).symLinkTarget();
        p.cmdline = QString::fromUtf8(sysfs::read(base + QStringLiteral("/cmdline"), 4096))
                        .replace(QChar(0), QLatin1Char(' ')).trimmed();

        const auto io = parsers::parsePidIo(sysfs::read(base + QStringLiteral("/io"), 4096));
        if (io.contains(QStringLiteral("read_bytes"))) {
            p.ioAvailable = true;
            p.ioReadTotal = io.value(QStringLiteral("read_bytes"));
            p.ioWriteTotal = io.value(QStringLiteral("write_bytes"));
        }

        cpu_set_t set;
        CPU_ZERO(&set);
        if (sched_getaffinity(pid, sizeof(set), &set) == 0) p.affinity = formatAffinity(set);

        out.processes.append(std::move(p));
    }
    return out;
}

QString LinuxProcessSource::terminate(int pid, bool force) {
    if (kill(pid, force ? SIGKILL : SIGTERM) == 0) return {};
    switch (errno) {
    case EPERM: return QStringLiteral("Permission denied — the process belongs to another user.");
    case ESRCH: return QStringLiteral("No such process.");
    default:    return QStringLiteral("kill() failed (errno %1)").arg(errno);
    }
}

QString LinuxProcessSource::setPriority(int pid, int niceValue) {
    errno = 0;
    if (setpriority(PRIO_PROCESS, pid, niceValue) == 0) return {};
    if (errno == EPERM || errno == EACCES)
        return QStringLiteral("Permission denied — you can only lower priority of your own processes, "
                              "or raise it if you are allowed (see `man nice`).");
    if (errno == ESRCH) return QStringLiteral("No such process.");
    return QStringLiteral("setpriority() failed (errno %1)").arg(errno);
}

QString LinuxProcessSource::setAffinity(int pid, const QString &cpuList) {
    const auto cpus = parseCpuList(cpuList);
    if (cpus.isEmpty()) return QStringLiteral("Empty CPU list.");
    const int maxCpu = int(QThread::idealThreadCount());
    for (int c : cpus)
        if (c < 0 || c >= CPU_SETSIZE || (maxCpu > 0 && c >= maxCpu))
            return QStringLiteral("CPU %1 does not exist.").arg(c);
    cpu_set_t set;
    CPU_ZERO(&set);
    for (int c : cpus) CPU_SET(c, &set);
    if (sched_setaffinity(pid, sizeof(set), &set) == 0) return {};
    if (errno == EPERM) return QStringLiteral("Permission denied — not your process.");
    if (errno == EINVAL) return QStringLiteral("Invalid affinity mask.");
    return QStringLiteral("sched_setaffinity() failed (errno %1)").arg(errno);
}

QVariantMap LinuxProcessSource::readExtras(int pid) {
    const QString base = QStringLiteral("/proc/") + QString::number(pid);
    if (!QFileInfo::exists(base)) return {};
    QVariantMap out;
    out.insert(QStringLiteral("cwd"), QFileInfo(base + QStringLiteral("/cwd")).symLinkTarget());
    out.insert(QStringLiteral("status"), QString::fromUtf8(sysfs::read(base + QStringLiteral("/status"), 16384)));
    out.insert(QStringLiteral("cgroup"), QString::fromUtf8(sysfs::read(base + QStringLiteral("/cgroup"), 4096).trimmed()));
    out.insert(QStringLiteral("fdCount"), QDir(base + QStringLiteral("/fd")).entryList(QDir::Files).size());
    QVariantMap env;
    const auto raw = parsers::parseEnviron(sysfs::read(base + QStringLiteral("/environ"), 16384));
    for (auto it = raw.constBegin(); it != raw.constEnd(); ++it) env.insert(it.key(), it.value());
    out.insert(QStringLiteral("environ"), env);
    return out;
}

bool LinuxNotificationSource::serverPresent() {
    QDBusInterface server(QStringLiteral("org.freedesktop.Notifications"),
                          QStringLiteral("/org/freedesktop/Notifications"),
                          QStringLiteral("org.freedesktop.Notifications"),
                          QDBusConnection::sessionBus());
    return server.isValid();
}

void LinuxNotificationSource::post(const Notification &note) {
    // The freedesktop Notify call: the app name and icon are what the notification daemon
    // shows, and the desktop-entry hint is how the click finds the application. Urgency 2 is
    // the critical level, which is the only one a daemon may show without a sound.
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    msg.setArguments({QStringLiteral("MrBrodacz Task Manager"), quint32(0),
                      QStringLiteral("utilities-system-monitor"), note.title, note.body, QStringList(),
                      QVariantMap{{QStringLiteral("urgency"), note.urgency},
                                  {QStringLiteral("desktop-entry"), QStringLiteral("com.mrbrodacz.TaskManager")}},
                      8000});
    QDBusConnection::sessionBus().send(msg);
}

namespace {

// Package-name shaped token: no path separators, no leading dash (option smuggling), limited
// charset. Anything else cannot reach the package manager as an argument.
bool isPackageName(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9._+][-A-Za-z0-9._+]*$"));
    return re.match(s).hasMatch();
}

} // namespace

// pkexec executes the binary directly rather than through a shell, so each entry states the
// exact argument shape it accepts. The two package operations name dnf because that is the
// tool the installed-package page already drives; when a distro without it is supported, the
// answer changes here and nowhere else.
QVector<PrivilegedAction> LinuxElevationSource::defaultActions() {
    return {
        {QStringLiteral("gpu.power.limit"), QStringLiteral("/usr/bin/nvidia-smi"),
         QStringLiteral("Set the GPU power limit"),
         [](const QStringList &a) {
             // exactly: -pl <integer>
             return a.size() == 2 && a.at(0) == QLatin1String("-pl")
                    && QRegularExpression(QStringLiteral("^[0-9]+$")).match(a.at(1)).hasMatch();
         }},
        {QStringLiteral("dnf.upgrade.security"), QStringLiteral("/usr/bin/dnf"),
         QStringLiteral("Install security updates"),
         [](const QStringList &a) {
             if (a.isEmpty() || a.at(0) != QLatin1String("upgrade")) return false;
             for (int i = 1; i < a.size(); ++i)
                 if (a.at(i) != QLatin1String("--security") && !isPackageName(a.at(i)))
                     return false;
             return true;
         }},
        {QStringLiteral("dnf.remove"), QStringLiteral("/usr/bin/dnf"),
         QStringLiteral("Remove packages"),
         [](const QStringList &a) {
             if (a.size() < 2 || a.at(0) != QLatin1String("remove")) return false;
             for (int i = 1; i < a.size(); ++i)
                 if (!isPackageName(a.at(i))) return false;
             return true;
         }},
    };
}

ElevationLauncher LinuxElevationSource::launcher() {
    // polkit's prompt helper. The fallback path is for a host where /usr/bin is not in the
    // environment PATH the app inherited, which happens when it is started from a desktop file.
    const QString found = QStandardPaths::findExecutable(QStringLiteral("pkexec"));
    return {QStringLiteral("pkexec"),
            found.isEmpty() ? QStringLiteral("/usr/bin/pkexec") : found,
            QStringLiteral("is a polkit agent running?")};
}

namespace {

const QString systemdService = QStringLiteral("org.freedesktop.systemd1");
const QString systemdManagerPath = QStringLiteral("/org/freedesktop/systemd1");
const QString dbusProperties = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusConnection busForScope(const QString &scope) {
    return scope == QLatin1String("system") ? QDBusConnection::systemBus()
                                           : QDBusConnection::sessionBus();
}

// systemd 262 exposes MainPID/MemoryCurrent/ExecMainStartTimestamp on the Service interface
// and FragmentPath on Unit. GetAll answers with an untyped a{sv} inside a variant: reading
// reply().arguments().first() yields a raw QDBusArgument whose toMap() is silently empty, so
// the reply is demarshalled as QVariantMap (6.12: 371 properties vs 0).
QVariantMap propertyReply(const QDBusPendingCall &call) {
    const QDBusPendingReply<QVariantMap> rep = call;
    return rep.isValid() ? rep.value() : QVariantMap();
}

} // namespace

void LinuxServiceSource::requestListing(QObject *owner, const QString &scope, const ListingReady &ready) {
    const auto bus = busForScope(scope);
    if (!bus.isConnected()) {
        ready(ServiceListing{{}, {}, {}, QStringLiteral("D-Bus %1 bus unavailable").arg(scope)});
        return;
    }
    registerSystemdRowTypes();
    QDBusInterface manager(systemdService, systemdManagerPath,
                           QStringLiteral("org.freedesktop.systemd1.Manager"), bus);
    const QDBusPendingReply<QList<SystemdUnitRow>> unitsReply =
        manager.asyncCall(QStringLiteral("ListUnits"));
    const QDBusPendingReply<QList<SystemdUnitFileRow>> filesReply =
        manager.asyncCall(QStringLiteral("ListUnitFiles"));

    // One table out of two replies: the loaded units, and the boot state of every unit file —
    // ListUnits only answers with loaded units, so a stopped service is found in the second one.
    auto listing = std::make_shared<ServiceListing>();
    auto arrived = std::make_shared<int>(0);
    auto finish = [listing, arrived, ready]() {
        if (++(*arrived) < 2) return;
        ready(*listing);
    };

    auto *unitsWatcher = new QDBusPendingCallWatcher(unitsReply, owner);
    QObject::connect(unitsWatcher, &QDBusPendingCallWatcher::finished, owner,
                     [unitsWatcher, unitsReply, listing, finish]() {
        if (unitsWatcher->isError()) {
            listing->error = unitsWatcher->error().message();
        } else {
            for (const auto &row : unitsReply.value()) {
                ServiceUnit u;
                u.name = row.name;
                u.description = row.description;
                u.loadState = row.load;
                u.activeState = row.active;
                u.subState = row.sub;
                u.objectPath = row.objectPath.path();
                listing->units.append(u);
            }
        }
        unitsWatcher->deleteLater();
        finish();
    });

    auto *filesWatcher = new QDBusPendingCallWatcher(filesReply, owner);
    QObject::connect(filesWatcher, &QDBusPendingCallWatcher::finished, owner,
                     [filesWatcher, filesReply, listing, finish]() {
        if (!filesWatcher->isError()) {
            for (const auto &row : filesReply.value())
                listing->fileStates.insert(QFileInfo(row.path).fileName(), row.state);
            // Derived from the map rather than the rows: the same unit file can be listed twice
            // (its /usr and /etc copies), and only the state the manager reports last counts.
            // A template unit needs an instance to start, so it is listed but never offered.
            for (auto it = listing->fileStates.constBegin(); it != listing->fileStates.constEnd(); ++it) {
                const QString &state = it.value();
                if (state != QLatin1String("enabled") && state != QLatin1String("enabled-runtime")) continue;
                if (!it.key().endsWith(QLatin1String(".service"))) continue;
                if (it.key().contains(QLatin1Char('@'))) continue;
                listing->bootCandidates.append({it.key(), state});
            }
        }
        filesWatcher->deleteLater();
        finish(); // unit-file info is optional — the join must not stall on it
    });
}

void LinuxServiceSource::requestCounters(QObject *owner, const QString &scope,
                                         const QString &objectPath, const CountersReady &ready) {
    if (objectPath.isEmpty()) { ready(std::nullopt); return; }
    QDBusInterface props(systemdService, objectPath, dbusProperties, busForScope(scope));
    auto *watcher = new QDBusPendingCallWatcher(
        props.asyncCall(QStringLiteral("GetAll"), QStringLiteral("org.freedesktop.systemd1.Service")),
        owner);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner, [watcher, ready]() {
        if (!watcher->isError()) {
            const QVariantMap m = propertyReply(*watcher);
            ServiceCounters c;
            c.pid = qint64(m.value(QStringLiteral("MainPID")).toULongLong());
            // An unaccounted unit answers with a value near the 64-bit maximum, which is not a
            // size anyone would want to see in a memory column.
            const qint64 mem = qint64(m.value(QStringLiteral("MemoryCurrent")).toULongLong());
            c.memoryBytes = (mem > 0 && mem < (1LL << 60)) ? mem : -1;
            c.startedUs = qint64(m.value(QStringLiteral("ExecMainStartTimestamp")).toULongLong());
            ready(c);
        } else {
            ready(std::nullopt);
        }
        watcher->deleteLater();
    });
}

void LinuxServiceSource::requestUnitInfo(QObject *owner, const QString &scope,
                                         const QString &objectPath, const UnitInfoReady &ready) {
    if (objectPath.isEmpty()) { ready(std::nullopt); return; }
    QDBusInterface props(systemdService, objectPath, dbusProperties, busForScope(scope));
    auto *watcher = new QDBusPendingCallWatcher(
        props.asyncCall(QStringLiteral("GetAll"), QStringLiteral("org.freedesktop.systemd1.Unit")),
        owner);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner, [watcher, ready]() {
        if (!watcher->isError()) {
            const QVariantMap m = propertyReply(*watcher);
            ServiceUnitInfo info;
            info.fragment = m.value(QStringLiteral("FragmentPath")).toString();
            info.loadState = m.value(QStringLiteral("LoadState")).toString();
            info.following = m.value(QStringLiteral("Following")).toString();
            // Absent for a unit the manager never resolved against a file, which the panel
            // then leaves at the state the listing reported.
            if (m.contains(QStringLiteral("UnitFileState")))
                info.unitFileState = m.value(QStringLiteral("UnitFileState")).toString();
            ready(info);
        } else {
            ready(std::nullopt);
        }
        watcher->deleteLater();
    });
}

void LinuxServiceSource::runAction(QObject *owner, const QString &scope, UnitAction action,
                                   const QString &unitName, const ActionReady &ready) {
    QString method;
    QVariantList args;
    QString succeeded;
    switch (action) {
    case UnitAction::Start:
        // StartUnit, StopUnit and RestartUnit are all (name, mode); omitting the mode makes
        // systemd reject the call with "Invalid arguments 's'".
        method = QStringLiteral("StartUnit");
        args = {unitName, QStringLiteral("replace")};
        succeeded = QStringLiteral("StartUnit %1").arg(unitName);
        break;
    case UnitAction::Stop:
        method = QStringLiteral("StopUnit");
        args = {unitName, QStringLiteral("replace")};
        succeeded = QStringLiteral("StopUnit %1").arg(unitName);
        break;
    case UnitAction::Restart:
        method = QStringLiteral("RestartUnit");
        args = {unitName, QStringLiteral("replace")};
        succeeded = QStringLiteral("RestartUnit %1").arg(unitName);
        break;
    case UnitAction::Enable:
        // EnableUnitFiles(as,b,b) / DisableUnitFiles(as,b) take an *array* of units, and the
        // flags are "no runtime-only change" plus "carry out the symlinks now".
        method = QStringLiteral("EnableUnitFiles");
        args = {QStringList{unitName}, false, true};
        succeeded = QStringLiteral("Enabled %1").arg(unitName);
        break;
    case UnitAction::Disable:
        method = QStringLiteral("DisableUnitFiles");
        args = {QStringList{unitName}, false};
        succeeded = QStringLiteral("Disabled %1").arg(unitName);
        break;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(systemdService, systemdManagerPath,
                                                      QStringLiteral("org.freedesktop.systemd1.Manager"),
                                                      method);
    msg.setArguments(args);
    auto *watcher = new QDBusPendingCallWatcher(busForScope(scope).asyncCall(msg), owner);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner,
                     [watcher, ready, method, unitName, succeeded]() {
                        // The manager's own error text is the useful part: it carries the polkit
                        // denial, the dependency cycle, or the missing unit.
                        if (watcher->isError())
                            ready(false, QStringLiteral("%1 %2: %3")
                                    .arg(method, unitName, watcher->error().message()));
                        else
                            ready(true, succeeded);
                        watcher->deleteLater();
                     });
}

QStringList LinuxServiceSource::criticalUnitHints() {
    // Stopping these would take the desktop, the network or the session down.
    return {
        QStringLiteral("NetworkManager"), QStringLiteral("systemd-logind"),
        QStringLiteral("systemd-"), QStringLiteral("dbus"), QStringLiteral("polkit"),
        QStringLiteral("sddm"), QStringLiteral("gdm"), QStringLiteral("plasma"),
        QStringLiteral("sshd"), QStringLiteral("firewalld"), QStringLiteral("udev"),
        QStringLiteral("ModemManager"), QStringLiteral("display-manager"),
    };
}

} // namespace platform
