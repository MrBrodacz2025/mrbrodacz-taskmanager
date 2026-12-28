#include "GpuCollector.h"
#include "PolkitRunner.h"
#include "Sysfs.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QProcess>
#include <QRegularExpression>
#include <QVector>
#include <cstring>

// ---- minimal NVML ABI (v1 structs, stable since driver ~304) -----------------
using nvmlDevice_t = void *;
struct nvmlUtilization { unsigned gpu; unsigned memory; };
struct nvmlMemory { unsigned long long total, free, used; };          // nvmlMemory_v1
struct nvmlProcInfo { unsigned pid; unsigned long long usedGpuMemory; unsigned gpuInstanceId, computeInstanceId; }; // v1

struct NvmlPrivate {
    QLibrary lib;
    bool ok = false;
    int (*init)(void) = nullptr;
    void (*shutdown)(void) = nullptr;
    const char *(*errorString)(int) = nullptr;
    int (*deviceCount)(unsigned *) = nullptr;
    int (*handleByIndex)(unsigned, nvmlDevice_t *) = nullptr;
    int (*name)(nvmlDevice_t, char *, unsigned) = nullptr;
    int (*driverVersion)(char *, unsigned) = nullptr;
    int (*temperature)(nvmlDevice_t, int, unsigned *) = nullptr;
    int (*utilRates)(nvmlDevice_t, nvmlUtilization *) = nullptr;
    int (*memInfo)(nvmlDevice_t, nvmlMemory *) = nullptr;
    int (*clock)(nvmlDevice_t, int, unsigned *) = nullptr;
    int (*powerUsage)(nvmlDevice_t, unsigned *) = nullptr;
    int (*powerLimit)(nvmlDevice_t, unsigned *) = nullptr;
    int (*powerConstraints)(nvmlDevice_t, unsigned *, unsigned *) = nullptr;
    int (*fanSpeed)(nvmlDevice_t, unsigned *) = nullptr;
    int (*gfxTasks)(nvmlDevice_t, nvmlProcInfo *, unsigned *) = nullptr;

    NvmlPrivate() {
        lib.setLoadHints(QLibrary::ResolveAllSymbolsHint);
        for (const QString &c : {QStringLiteral("libnvidia-ml.so.1"),
                                 QStringLiteral("/usr/lib64/nvidia/libnvidia-ml.so.1"),
                                 QStringLiteral("/usr/lib/x86_64-linux-gnu/libnvidia-ml.so.1")}) {
            lib.setFileName(c);
            if (lib.load()) break;
        }
        if (!lib.isLoaded()) return;
        init = (int (*)(void))lib.resolve("nvmlInit_v2");
        if (!init) init = (int (*)(void))lib.resolve("nvmlInit");
        shutdown = (void (*)(void))lib.resolve("nvmlShutdown");
        errorString = (const char *(*)(int))lib.resolve("nvmlErrorString");
        deviceCount = (int (*)(unsigned *))lib.resolve("nvmlDeviceGetCount_v2");
        handleByIndex = (int (*)(unsigned, nvmlDevice_t *))lib.resolve("nvmlDeviceGetHandleByIndex_v2");
        name = (int (*)(nvmlDevice_t, char *, unsigned))lib.resolve("nvmlDeviceGetName");
        driverVersion = (int (*)(char *, unsigned))lib.resolve("nvmlSystemGetDriverVersion");
        temperature = (int (*)(nvmlDevice_t, int, unsigned *))lib.resolve("nvmlDeviceGetTemperature");
        utilRates = (int (*)(nvmlDevice_t, nvmlUtilization *))lib.resolve("nvmlDeviceGetUtilizationRates");
        memInfo = (int (*)(nvmlDevice_t, nvmlMemory *))lib.resolve("nvmlDeviceGetMemoryInfo");
        clock = (int (*)(nvmlDevice_t, int, unsigned *))lib.resolve("nvmlDeviceGetClockInfo");
        powerUsage = (int (*)(nvmlDevice_t, unsigned *))lib.resolve("nvmlDeviceGetPowerUsage");
        powerLimit = (int (*)(nvmlDevice_t, unsigned *))lib.resolve("nvmlDeviceGetEnforcedPowerLimit");
        powerConstraints = (int (*)(nvmlDevice_t, unsigned *, unsigned *))lib.resolve("nvmlDeviceGetPowerManagementLimitConstraints");
        fanSpeed = (int (*)(nvmlDevice_t, unsigned *))lib.resolve("nvmlDeviceGetFanSpeed");
        gfxTasks = (int (*)(nvmlDevice_t, nvmlProcInfo *, unsigned *))lib.resolve("nvmlDeviceGetGraphicsRunningTasks");
        ok = init && deviceCount && handleByIndex && name && temperature && utilRates && memInfo;
    }
    QString err(int rc) const { return errorString && rc ? QString::fromLatin1(errorString(rc)) : QStringLiteral("NVML error %1").arg(rc); }
};

GpuCollector::GpuCollector(QObject *parent) : QObject(parent) {}

GpuCollector::~GpuCollector() {
    if (nvmlUp_ && nvml_ && nvml_->ok && nvml_->shutdown) nvml_->shutdown();
    delete nvml_;
}

void GpuCollector::setWindowSeconds(int s) {
    for (Series *h : {&utilHist_, &vramHist_, &tempHist_, &powerHist_}) h->setWindowMs(s * 1000);
    emit historyChanged();
}

static QString lspciName(const QString &slot) {
    static QHash<QString, QString> cache;
    if (cache.contains(slot)) return cache.value(slot);
    QString out;
    QProcess p;
    p.start(QStringLiteral("lspci"), {QStringLiteral("-s"), slot});
    if (p.waitForFinished(1500)) {
        const QString line = QString::fromUtf8(p.readAllStandardOutput());
        const int colon = line.indexOf(QLatin1String(": ", line.indexOf(slot) + slot.size()));
        if (colon > 0) out = line.mid(colon + 2).trimmed();
    }
    cache.insert(slot, out);
    return out;
}

// Return codes that mean the driver session can no longer answer, so nothing
// works until nvmlInit() runs again. Everything else (not supported, bad size,
// timeout) is per-call and leaves the session usable.
static bool nvmlSessionDead(int rc) {
    return rc == 1 || rc == 9 || rc == 15 || rc == 16 || rc == 17 || rc == 18 || rc == 999;
}

// NVML is initialised once and kept open across refreshes. Each nvmlInit()
// allocates driver-side state that NVML counts inside "used" VRAM, so pairing it
// with a shutdown every tick made the app report its own churn: the reading
// oscillated by ~70 MiB per second on a 16 GB card while real usage was flat.
// A dead session is closed here and reopened by the next refresh(), which is the
// driver-reload safety the per-cycle pair used to provide.
bool GpuCollector::readNvml(QVariantList &devices, QVariantMap &procUsage) {
    if (!nvml_->ok) {
        nvmlFailed_ = true;
        nvmlError_ = nvml_->lib.isLoaded() ? QStringLiteral("NVML ABI incomplete")
                                           : QStringLiteral("libnvidia-ml.so.1 not found");
        return false;
    }
    if (!nvmlUp_) {
        const int rc = nvml_->init();
        if (rc != 0) {
            nvmlFailed_ = true;
            nvmlError_ = nvml_->err(rc);
            return false;
        }
        nvmlUp_ = true;
    }

    QVariantList devs;
    QVariantMap usage;
    int fatal = 0;
    const auto call = [&fatal](int rc) {
        if (rc != 0 && nvmlSessionDead(rc)) fatal = rc;
        return rc == 0;
    };

    char buf[256] = {};
    if (nvml_->driverVersion) nvml_->driverVersion(buf, sizeof(buf));
    const QString driver = QString::fromLatin1(buf);
    unsigned count = 0;
    if (call(nvml_->deviceCount(&count))) {
        for (unsigned i = 0; i < count && !fatal; ++i) {
            nvmlDevice_t dev = nullptr;
            if (!call(nvml_->handleByIndex(i, &dev)) || !dev) continue;
            QVariantMap d;
            d[QStringLiteral("index")] = int(i);
            d[QStringLiteral("vendor")] = QStringLiteral("nvidia");
            d[QStringLiteral("backend")] = QStringLiteral("NVML");
            memset(buf, 0, sizeof(buf));
            if (call(nvml_->name(dev, buf, sizeof(buf)))) d[QStringLiteral("name")] = QString::fromUtf8(buf);
            d[QStringLiteral("driver")] = driver;
            unsigned v = 0;
            d[QStringLiteral("temperature")] = call(nvml_->temperature(dev, 0, &v)) ? double(v) : -1.0;
            nvmlUtilization util{};
            if (call(nvml_->utilRates(dev, &util))) {
                d[QStringLiteral("utilization")] = double(util.gpu);
                d[QStringLiteral("memUtilization")] = double(util.memory);
            } else {
                d[QStringLiteral("utilization")] = -1.0;
                d[QStringLiteral("memUtilization")] = -1.0;
            }
            nvmlMemory mem{};
            if (call(nvml_->memInfo(dev, &mem))) {
                d[QStringLiteral("vramTotal")] = double(mem.total);
                d[QStringLiteral("vramUsed")] = double(mem.used);
            }
            if (nvml_->clock) {
                if (call(nvml_->clock(dev, 1, &v))) d[QStringLiteral("gpuClock")] = double(v); // GRAPHICS
                if (call(nvml_->clock(dev, 3, &v))) d[QStringLiteral("memClock")] = double(v); // MEM
            }
            if (nvml_->powerUsage && call(nvml_->powerUsage(dev, &v))) d[QStringLiteral("powerWatts")] = v / 1000.0;
            if (nvml_->powerLimit && call(nvml_->powerLimit(dev, &v))) d[QStringLiteral("powerLimit")] = v / 1000.0;
            // Enforced-limit range (watts) for the PowerPage slider bounds.
            unsigned pmin = 0, pmax = 0;
            if (nvml_->powerConstraints && call(nvml_->powerConstraints(dev, &pmin, &pmax)) && pmax > 0) {
                d[QStringLiteral("powerMinLimit")] = pmin / 1000.0;
                d[QStringLiteral("powerMaxLimit")] = pmax / 1000.0;
            } else {
                d[QStringLiteral("powerMinLimit")] = -1.0;
                d[QStringLiteral("powerMaxLimit")] = -1.0;
            }
            if (nvml_->fanSpeed && call(nvml_->fanSpeed(dev, &v))) d[QStringLiteral("fanPercent")] = v > 0 ? double(v) : -1.0;
            if (nvml_->gfxTasks) {
                unsigned n = 0;
                call(nvml_->gfxTasks(dev, nullptr, &n));
                if (n > 0 && n <= 512) {
                    QVector<nvmlProcInfo> procs(n);
                    unsigned got = n;
                    if (call(nvml_->gfxTasks(dev, procs.data(), &got)))
                        for (unsigned k = 0; k < got; ++k)
                            usage.insert(QString::number(procs[k].pid), QVariantMap{
                                {QStringLiteral("memKb"), double(procs[k].usedGpuMemory / 1024.0)}});
                }
            }
            devs.append(d);
        }
    }

    if (fatal) { // publish nothing from a half-read cycle; retry from scratch next tick
        if (nvml_->shutdown) nvml_->shutdown();
        nvmlUp_ = false;
        nvmlFailed_ = true;
        nvmlError_ = nvml_->err(fatal);
        return false;
    }
    nvmlFailed_ = false;
    nvmlError_.clear();
    devices = devs;
    procUsage = usage;
    return true;
}

void GpuCollector::refresh() {
    QVariantList devices;
    QVariantMap procUsage;

    if (!nvml_) nvml_ = new NvmlPrivate();

    QString nvidiaDriver;
    { // /proc/driver/nvidia works even when NVML mismatches (module loaded)
        const QString info = sysfs::readText(QStringLiteral("/proc/driver/nvidia/version"));
        static const QRegularExpression re(QStringLiteral("Kernel Module\\s+([\\d.]+)"));
        if (const auto m = re.match(info); m.hasMatch()) nvidiaDriver = m.captured(1);
    }

    const bool nvmlWorks = readNvml(devices, procUsage);

    probeSysfsGpus(devices, nvidiaDriver, nvmlWorks);

    // Primary GPU: discrete first (nvidia → amd → intel)
    for (const QString &v : {QStringLiteral("nvidia"), QStringLiteral("amd"), QStringLiteral("intel")})
        for (const auto &dv : devices) {
            const auto d = dv.toMap();
            if (d.value(QStringLiteral("vendor")).toString() == v) {
                if (v == QLatin1String("amd") || v == QLatin1String("intel")) {
                    // prefer cards with real sysfs telemetry
                    if (d.value(QStringLiteral("utilization"), -1.0).toDouble() < 0
                        && !primary_.isEmpty() && primary_.value(QStringLiteral("utilization"), -1.0).toDouble() >= 0)
                        continue;
                }
                primary_ = d;
                break;
            }
        }

    recomputeLimitFlags();

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!primary_.isEmpty()) {
        const double util = primary_.value(QStringLiteral("utilization")).toDouble();
        const double vram = primary_.value(QStringLiteral("vramTotal")).toDouble() > 0
            ? 100.0 * primary_.value(QStringLiteral("vramUsed")).toDouble() / primary_.value(QStringLiteral("vramTotal")).toDouble() : -1;
        const double temp = primary_.value(QStringLiteral("temperature")).toDouble();
        const double power = primary_.value(QStringLiteral("powerWatts")).toDouble();
        if (util >= 0) utilHist_.push(now, util);
        if (vram >= 0) vramHist_.push(now, vram);
        if (temp >= 0) tempHist_.push(now, temp);
        if (power >= 0) powerHist_.push(now, power);
    }
    procUsage_ = procUsage;

    devices_ = devices;
    emit devicesChanged();
    emit primaryChanged();
    emit historyChanged();
}

void GpuCollector::probeSysfsGpus(QVariantList &devices, const QString &nvidiaDriver, bool nvmlHandled) {
    int nvidiaSeen = 0;
    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const auto &card : drm.entryList({QStringLiteral("card[0-9]")}, QDir::Dirs)) {
        const QString devPath = drm.filePath(card) + QStringLiteral("/device");
        const QString vendor = sysfs::readText(devPath + QStringLiteral("/vendor"));
        const QString slotBase = QFileInfo(devPath).symLinkTarget().isEmpty()
            ? QFileInfo(devPath + QStringLiteral("/..")).fileName()
            : QFileInfo(devPath).symLinkTarget();
        QString slot = QFileInfo(slotBase).fileName();
        if (slot.startsWith(QStringLiteral("../"))) slot = slot.mid(3);

        QVariantMap d;
        d[QStringLiteral("card")] = card;
        if (vendor == QLatin1String("0x1002")) d[QStringLiteral("vendor")] = QStringLiteral("amd");
        else if (vendor == QLatin1String("0x8086")) d[QStringLiteral("vendor")] = QStringLiteral("intel");
        else if (vendor == QLatin1String("0x10de")) d[QStringLiteral("vendor")] = QStringLiteral("nvidia");
        else continue;

        d[QStringLiteral("pciSlot")] = slot;
        d[QStringLiteral("name")] = lspciName(slot);
        d[QStringLiteral("backend")] = QStringLiteral("sysfs");
        d[QStringLiteral("utilization")] = -1.0;
        d[QStringLiteral("memUtilization")] = -1.0;
        d[QStringLiteral("temperature")] = -1.0;
        d[QStringLiteral("powerWatts")] = -1.0;
        d[QStringLiteral("powerMinLimit")] = -1.0;
        d[QStringLiteral("powerMaxLimit")] = -1.0;

        if (d[QStringLiteral("vendor")] == QLatin1String("amd")) {
            d[QStringLiteral("backend")] = QStringLiteral("amdgpu sysfs");
            if (const auto b = sysfs::readNumber(devPath + QStringLiteral("/gpu_busy_percent"))) d[QStringLiteral("utilization")] = *b;
            if (const auto v = sysfs::readNumber(devPath + QStringLiteral("/mem_info_vram_used"))) d[QStringLiteral("vramUsed")] = *v;
            if (const auto v = sysfs::readNumber(devPath + QStringLiteral("/mem_info_vram_total"))) d[QStringLiteral("vramTotal")] = *v;
            if (const auto drv = sysfs::readNumber(QStringLiteral("/sys/module/amdgpu/version"))) d[QStringLiteral("driver")] = QStringLiteral("amdgpu");
            // hwmon side: temps, clocks, power, fans
            const QString hwmonLink = sysfs::read(devPath + QStringLiteral("/hwmon")); // dir name via entryList below
            Q_UNUSED(hwmonLink)
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const auto &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                if (sysfs::readText(hmDir.filePath(h) + QStringLiteral("/name")) != QLatin1String("amdgpu")) continue;
                const QString base = hmDir.filePath(h);
                for (const auto &f : QDir(base).entryList({QStringLiteral("temp*_input")}, QDir::Files)) {
                    const auto t = sysfs::readNumber(base + QLatin1Char('/') + f);
                    if (t) { d[QStringLiteral("temperature")] = std::max(d[QStringLiteral("temperature")].toDouble(), *t / 1000.0); break; }
                }
                for (const auto &f : QDir(base).entryList({QStringLiteral("freq1_input"), QStringLiteral("freq2_input")}, QDir::Files)) {
                    const auto c = sysfs::readNumber(base + QLatin1Char('/') + f);
                    if (c && f.startsWith(QLatin1String("freq1"))) d[QStringLiteral("gpuClock")] = *c;
                    if (c && f.startsWith(QLatin1String("freq2"))) d[QStringLiteral("memClock")] = *c;
                }
                if (const auto p = sysfs::readNumber(base + QStringLiteral("/power1_average"))) d[QStringLiteral("powerWatts")] = *p / 1000.0;
            }
        } else if (d[QStringLiteral("vendor")] == QLatin1String("intel")) {
            d[QStringLiteral("backend")] = QStringLiteral("i915/xe sysfs");
            for (const QString &p : {devPath + QStringLiteral("/gt/gt0/gt_cur_freq_mhz"),
                                     devPath + QStringLiteral("/gt_cur_freq_mhz")})
                if (const auto f = sysfs::readNumber(p)) { d[QStringLiteral("gpuClock")] = *f; break; }
            for (const QString &p : {devPath + QStringLiteral("/gt/gt0/gt_max_freq_mhz"),
                                     devPath + QStringLiteral("/gt_max_freq_mhz")})
                if (const auto f = sysfs::readNumber(p)) { d[QStringLiteral("maxClock")] = *f; break; }
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const auto &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const auto t = sysfs::readNumber(hmDir.filePath(h) + QStringLiteral("/temp1_input"));
                if (t) { d[QStringLiteral("temperature")] = *t / 1000.0; break; }
            }
        } else if (d[QStringLiteral("vendor")] == QLatin1String("nvidia")) {
            if (!nvidiaDriver.isEmpty()) d[QStringLiteral("driver")] = nvidiaDriver;
            const QDir hmDir(devPath + QStringLiteral("/hwmon"));
            for (const auto &h : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const auto t = sysfs::readNumber(hmDir.filePath(h) + QStringLiteral("/temp1_input"));
                if (t) { d[QStringLiteral("temperature")] = *t / 1000.0; break; }
            }
        }

        // NVML already enumerated NVIDIA GPUs with richer data — no sysfs duplicates.
        if (nvmlHandled && d.value(QStringLiteral("vendor")).toString() == QLatin1String("nvidia"))
            continue;
        devices.append(d);
    }
}

void GpuCollector::recomputeLimitFlags() {
    // Setting a limit needs: an NVIDIA primary, a known range, and a live polkit
    // runner with the gpu.power.limit action registered (§5.7).
    const bool nvidia = primary_.value(QStringLiteral("vendor")).toString() == QLatin1String("nvidia");
    const double lo = primary_.value(QStringLiteral("powerMinLimit")).toDouble();
    const double hi = primary_.value(QStringLiteral("powerMaxLimit")).toDouble();
    const bool range = lo > 0 && hi >= lo;
    const bool now = nvidia && range && polkit_ && polkit_->hasAction(QStringLiteral("gpu.power.limit"));
    if (now != canSetPowerLimit_) {
        canSetPowerLimit_ = now;
        emit primaryChanged();
    }
}

QString GpuCollector::applyPowerLimit(int watts) {
    if (!polkit_) return QStringLiteral("Privileged actions are unavailable.");
    const double lo = primary_.value(QStringLiteral("powerMinLimit")).toDouble();
    const double hi = primary_.value(QStringLiteral("powerMaxLimit")).toDouble();
    if (lo <= 0 || hi < lo) return QStringLiteral("The GPU does not report an adjustable power range.");
    const int clamped = int(std::clamp<double>(watts, lo, hi));
    return polkit_->start(QStringLiteral("gpu.power.limit"),
                          {QStringLiteral("-pl"), QString::number(clamped)});
}

QString GpuCollector::restorePowerLimit() {
    // "Restore" re-applies the driver's enforced (default) limit, which NVML
    // reports each refresh as powerLimit. -pl expects an integer watt value.
    const double def = primary_.value(QStringLiteral("powerLimit")).toDouble();
    if (def <= 0) return QStringLiteral("No default power limit is reported by the driver.");
    return applyPowerLimit(int(qRound(def)));
}
