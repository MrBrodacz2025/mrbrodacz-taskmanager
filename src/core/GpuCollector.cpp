#include "GpuCollector.h"
#include "PolkitRunner.h"
#include "platform/TelemetrySources.h"

#include <QDateTime>
#include <QLibrary>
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

    explicit NvmlPrivate(const QStringList &candidates) {
        lib.setLoadHints(QLibrary::ResolveAllSymbolsHint);
        for (const QString &c : candidates) {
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

GpuCollector::GpuCollector(platform::IGpuSource *source, QObject *parent)
    : QObject(parent), source_(source) {}

GpuCollector::~GpuCollector() {
    if (nvmlUp_ && nvml_ && nvml_->ok && nvml_->shutdown) nvml_->shutdown();
    delete nvml_;
}

void GpuCollector::setWindowSeconds(int s) {
    for (Series *h : {&utilHist_, &vramHist_, &tempHist_, &powerHist_}) h->setWindowMs(s * 1000);
    emit historyChanged();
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
    if (!source_) {
        nvmlFailed_ = true;
        nvmlError_ = QStringLiteral("NVML is unavailable on this platform");
        return false;
    }
    if (!nvml_->ok) {
        nvmlFailed_ = true;
        // Naming the library the platform asked for, rather than a hard-coded soname, so
        // the reason stays true wherever the backend points somewhere else.
        nvmlError_ = nvml_->lib.isLoaded()
            ? QStringLiteral("NVML ABI incomplete")
            : QStringLiteral("%1 not found").arg(source_->nvmlCandidates().value(0));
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

    if (!nvml_) nvml_ = new NvmlPrivate(source_ ? source_->nvmlCandidates() : QStringList());

    // Read even when NVML works: this is the fallback that still answers when the loaded
    // kernel module and the userspace library disagree.
    const QString nvidiaDriver = source_ ? source_->nvidiaDriverVersion().value_or(QString())
                                         : QString();

    const bool nvmlWorks = readNvml(devices, procUsage);

    if (source_) {
        for (const auto &c : source_->probeCards()) {
            // NVML already enumerated NVIDIA GPUs with richer data — no sysfs duplicates.
            if (nvmlWorks && c.vendor == QLatin1String("nvidia")) continue;
            QVariantMap d;
            d[QStringLiteral("card")] = c.card;
            d[QStringLiteral("vendor")] = c.vendor;
            d[QStringLiteral("pciSlot")] = c.pciSlot;
            d[QStringLiteral("name")] = c.name;
            d[QStringLiteral("backend")] = c.backend;
            // The six metrics the charts plot always exist in the map; "not reported" is
            // the -1 the UI already knows how to hide, never a zero.
            d[QStringLiteral("utilization")] = c.utilization.value_or(-1.0);
            d[QStringLiteral("memUtilization")] = c.memUtilization.value_or(-1.0);
            d[QStringLiteral("temperature")] = c.temperatureC.value_or(-1.0);
            d[QStringLiteral("powerWatts")] = c.powerWatts.value_or(-1.0);
            d[QStringLiteral("powerMinLimit")] = c.powerMinLimit.value_or(-1.0);
            d[QStringLiteral("powerMaxLimit")] = c.powerMaxLimit.value_or(-1.0);
            if (c.vramUsed) d[QStringLiteral("vramUsed")] = *c.vramUsed;
            if (c.vramTotal) d[QStringLiteral("vramTotal")] = *c.vramTotal;
            if (!c.driver.isEmpty()) d[QStringLiteral("driver")] = c.driver;
            if (c.gpuClock) d[QStringLiteral("gpuClock")] = *c.gpuClock;
            if (c.memClock) d[QStringLiteral("memClock")] = *c.memClock;
            if (c.maxClock) d[QStringLiteral("maxClock")] = *c.maxClock;
            devices.append(d);
        }
    }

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
