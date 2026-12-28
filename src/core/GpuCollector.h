#pragma once

#include "Series.h"
#include <QObject>
#include <QVariant>

class PolkitRunner;
namespace platform { class IGpuSource; }

// Multi-vendor GPU monitor:
//  - NVIDIA via NVML — the API is NVIDIA's own and the same on every OS it ships on, so
//    the call sequence lives here and only the library's location comes from the platform
//  - AMD and Intel via whatever the platform's IGpuSource can see (sysfs on Linux)
// Unavailable metrics stay empty/negative; nothing is ever fabricated.
class GpuCollector : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool hasGpu READ hasGpu NOTIFY devicesChanged)
    Q_PROPERTY(bool nvmlFailed READ nvmlFailed NOTIFY devicesChanged)
    Q_PROPERTY(QString nvmlError READ nvmlError NOTIFY devicesChanged)

    // Primary GPU convenience properties + 60 s histories
    Q_PROPERTY(double utilization READ utilization NOTIFY primaryChanged)
    Q_PROPERTY(double memoryUtilization READ memoryUtilization NOTIFY primaryChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY primaryChanged)
    Q_PROPERTY(double vramUsed READ vramUsed NOTIFY primaryChanged)
    Q_PROPERTY(double vramTotal READ vramTotal NOTIFY primaryChanged)
    Q_PROPERTY(double gpuClock READ gpuClock NOTIFY primaryChanged)
    Q_PROPERTY(double memClock READ memClock NOTIFY primaryChanged)
    Q_PROPERTY(double powerWatts READ powerWatts NOTIFY primaryChanged)
    Q_PROPERTY(double powerLimit READ powerLimit NOTIFY primaryChanged)
    // Enforced-power-limit range from NVML (mockup 03 slider bounds). -1 when the
    // driver does not report constraints, so the UI shows the §4 fallback instead
    // of an editable slider bound to nothing.
    Q_PROPERTY(double powerMinLimit READ powerMinLimit NOTIFY primaryChanged)
    Q_PROPERTY(double powerMaxLimit READ powerMaxLimit NOTIFY primaryChanged)
    Q_PROPERTY(double fanPercent READ fanPercent NOTIFY primaryChanged)
    // A power-limit write goes through the shared PolkitRunner (nvidia-smi -pl,
    // §5.7); the app itself never runs as root. Only set when the primary is an
    // NVIDIA card with a known range and a registered polkit action.
    Q_PROPERTY(bool canSetPowerLimit READ canSetPowerLimit NOTIFY primaryChanged)
    Q_PROPERTY(QVariantList utilHistory READ utilHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList vramHistory READ vramHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList tempHistory READ tempHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList powerHistory READ powerHistory NOTIFY historyChanged)
    // pid -> {"util": percent, "memKb": MB} for processes using the primary GPU
    Q_PROPERTY(QVariantMap processUsage READ processUsage NOTIFY devicesChanged)

public:
    // The source is borrowed from platform::Platform and may be null, in which case no
    // adapter is ever published — the GPU pages read "no GPU detected", not "0 %".
    explicit GpuCollector(platform::IGpuSource *source, QObject *parent = nullptr);
    ~GpuCollector() override;
    QVariantMap processUsage() const { return procUsage_; }
    // C++ consumers (Notifier) read the primary device directly.
    double utilization() const { return primary_.value(QStringLiteral("utilization")).toDouble(); }
    double temperature() const { return primary_.value(QStringLiteral("temperature")).toDouble(); }
    double vramUsed() const { return primary_.value(QStringLiteral("vramUsed")).toDouble(); }
    double vramTotal() const { return primary_.value(QStringLiteral("vramTotal")).toDouble(); }

    // Wiring hook (main.cpp): lets applyPowerLimit() route through polkit without
    // GpuCollector owning the runner's lifetime.
    void setPolkit(PolkitRunner *p) { polkit_ = p; recomputeLimitFlags(); }

public slots:
    void refresh();
    void setWindowSeconds(int s);
    void seedHistory(const QVariantList &v, int stepMs) { utilHist_.seed(v, stepMs); }
    QVariantList utilHistory() const { return utilHist_.valuesList(); }
    // Public snapshot for cross-session history persistence.
    QVariantList persistedHistory() const { return utilHist_.valuesList(); }

    // Applies a clamped power limit via PolkitRunner. Returns the runner's error
    // string (empty == launched) so the caller can surface a toast; the actual
    // completion arrives on PolkitRunner::completed and re-reads on next tick.
    Q_INVOKABLE QString applyPowerLimit(int watts);
    // Restores the driver-reported default (enforced) limit.
    Q_INVOKABLE QString restorePowerLimit();

signals:
    void devicesChanged();
    void primaryChanged();
    void historyChanged();

private:
    QVariantList devices() const { return devices_; }
    bool hasGpu() const { return !devices_.isEmpty(); }
    bool nvmlFailed() const { return nvmlFailed_; }
    QString nvmlError() const { return nvmlError_; }
    double memoryUtilization() const { return primary_.value(QStringLiteral("memUtilization")).toDouble(); }
    double gpuClock() const { return primary_.value(QStringLiteral("gpuClock")).toDouble(); }
    double memClock() const { return primary_.value(QStringLiteral("memClock")).toDouble(); }
    double powerWatts() const { return primary_.value(QStringLiteral("powerWatts")).toDouble(); }
    double powerLimit() const { return primary_.value(QStringLiteral("powerLimit")).toDouble(); }
    double powerMinLimit() const { return primary_.value(QStringLiteral("powerMinLimit")).toDouble(); }
    double powerMaxLimit() const { return primary_.value(QStringLiteral("powerMaxLimit")).toDouble(); }
    double fanPercent() const { return primary_.value(QStringLiteral("fanPercent")).toDouble(); }
    bool canSetPowerLimit() const { return canSetPowerLimit_; }
    QVariantList vramHistory() const { return vramHist_.valuesList(); }
    QVariantList tempHistory() const { return tempHist_.valuesList(); }
    QVariantList powerHistory() const { return powerHist_.valuesList(); }

    bool readNvml(QVariantList &devices, QVariantMap &procUsage);
    void recomputeLimitFlags();

    QVariantList devices_;
    platform::IGpuSource *source_;
    QVariantMap primary_;
    QVariantMap procUsage_;
    Series utilHist_, vramHist_, tempHist_, powerHist_;
    bool nvmlFailed_ = false;
    bool nvmlUp_ = false; // NVML session kept between refreshes
    bool canSetPowerLimit_ = false;
    QString nvmlError_;
    PolkitRunner *polkit_ = nullptr;

    struct NvmlPrivate *nvml_ = nullptr; // dlopen handles, kept private
};
