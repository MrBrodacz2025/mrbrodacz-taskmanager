#include "LinuxSources.h"

#include "core/Parsers.h"
#include "core/Sysfs.h"

#include <QDir>
#include <QHash>
#include <QSet>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QVariant>

#include <sys/statvfs.h>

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

} // namespace platform
