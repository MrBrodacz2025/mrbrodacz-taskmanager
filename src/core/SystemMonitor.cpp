#include "SystemMonitor.h"

#include "CpuCollector.h"
#include "DiskCollector.h"
#include "GameMonitor.h"
#include "GpuCollector.h"
#include "HistoryStore.h"
#include "MemCollector.h"
#include "NetCollector.h"
#include "ProcessModel.h"
#include "SensorsCollector.h"
#include "UserSessionModel.h"

#include <QTimer>

#include "platform/Platform.h"

SystemMonitor::SystemMonitor(QObject *parent) : QObject(parent) {
    // Collectors must stay on the GUI thread: QML binds to their notify
    // signals, which Qt forbids across threads. The heavy /proc walk inside
    // ProcessModel::refresh() is dispatched to a QtConcurrent thread instead.
    //
    // Where the numbers come from is a platform::Platform decision: a collector is
    // handed the source for its capability, or nullptr when the running operating
    // system has no backend, and it publishes nothing rather than a guess. The heavy
    // process-table read is dispatched to a QtConcurrent thread by ProcessModel itself.
    const platform::Platform &os = platform::Platform::get();
    cpu_ = new CpuCollector(os.cpu(), this);
    mem_ = new MemCollector(os.memory(), this);
    disk_ = new DiskCollector(os.disk(), this);
    net_ = new NetCollector(os.net(), this);
    sensors_ = new SensorsCollector(os.sensor(), os.system(), this);
    gpu_ = new GpuCollector(os.gpu(), this);
    processes_ = new ProcessModel(os.process(), this);
    game_ = new GameMonitor(this);
    users_ = new UserSessionModel(this);
    users_->setProcessModel(processes_);

    // Long-history persistence (§5.6). HistoryStore owns the DB and is fed from
    // the existing collectors through a provider callback, so it never re-walks
    // /proc and stays decoupled from the collector types. Driven by the same
    // 1 s tick; it is additive and does not touch the in-RAM history ring (D5).
    history_ = new HistoryStore(this);
    history_->setProvider([this] {
        // Read the collectors' published Qt properties (the same values QML
        // binds to), so HistoryStore stays decoupled from the collector types and
        // no /proc path is re-walked here. GPU-sourced metrics are gated on
        // hasGpu so an absent GPU is recorded as NULL, never a fake 0 (§4).
        auto val = [](const QObject *o, const char *name) { return o->property(name).toDouble(); };
        const bool hasGpu = gpu_->property("hasGpu").toBool();
        const double vramTotal = val(gpu_, "vramTotal");
        QVariantMap m;
        m.insert(HistoryStore::kCpu, val(cpu_, "usage"));
        m.insert(HistoryStore::kMem, val(mem_, "usagePercent"));
        m.insert(HistoryStore::kSwap, val(mem_, "swapPercent"));
        m.insert(HistoryStore::kGpu, hasGpu ? val(gpu_, "utilization") : -1.0);
        m.insert(HistoryStore::kVram, hasGpu && vramTotal > 0 ? val(gpu_, "vramUsed") / vramTotal * 100.0 : -1.0);
        m.insert(HistoryStore::kNetRx, val(net_, "rxRate"));
        m.insert(HistoryStore::kNetTx, val(net_, "txRate"));
        m.insert(HistoryStore::kDiskRead, val(disk_, "readRate"));
        m.insert(HistoryStore::kDiskWrite, val(disk_, "writeRate"));
        m.insert(HistoryStore::kCpuTemp, val(sensors_, "cpuTemp"));
        m.insert(HistoryStore::kGpuTemp, hasGpu ? val(gpu_, "temperature") : -1.0);
        m.insert(HistoryStore::kGpuWatt, hasGpu ? val(gpu_, "powerWatts") : -1.0);
        return m;
    });
    connect(this, &SystemMonitor::ticked, history_, &HistoryStore::onTick);
}

SystemMonitor::~SystemMonitor() = default;

void SystemMonitor::setRefreshMs(int ms) {
    ms = qBound(250, ms, 10000);
    if (ms == refreshMs_) return;
    refreshMs_ = ms;
    emit refreshMsChanged();
    if (timer_) timer_->setInterval(ms);
}

void SystemMonitor::setHistorySeconds(int s) {
    s = qBound(10, s, 600);
    if (s == historySeconds_) return;
    historySeconds_ = s;
    emit historySecondsChanged();
    cpu_->setWindowSeconds(s);
    mem_->setWindowSeconds(s);
    disk_->setWindowSeconds(s);
    net_->setWindowSeconds(s);
    gpu_->setWindowSeconds(s);
    sensors_->setWindowSeconds(s);
}

void SystemMonitor::start() {
    if (running_) return;
    if (!timer_) {
        timer_ = new QTimer(this);
        timer_->setTimerType(Qt::CoarseTimer);
        connect(timer_, &QTimer::timeout, this, &SystemMonitor::onTick);
    }
    timer_->setInterval(refreshMs_);
    running_ = true;
    emit runningChanged();
    timer_->start();
    setHistorySeconds(historySeconds_);
}

void SystemMonitor::stop() {
    if (!running_) return;
    if (timer_) timer_->stop();
    running_ = false;
    emit runningChanged();
}

void SystemMonitor::configureHistory(bool enabled, int sampleSeconds, int retentionHours, int maxMb) {
    if (!history_) return;
    history_->setSampleSeconds(sampleSeconds);
    history_->setRetentionHours(retentionHours);
    history_->setMaxMb(maxMb);
    history_->setEnabled(enabled); // opens the DB when turning on; no-op otherwise
}

QVariantMap SystemMonitor::historySnapshot() const {
    return {{QStringLiteral("cpu"), cpu_->persistedHistory()},
            {QStringLiteral("mem"), mem_->persistedHistory()},
            {QStringLiteral("gpu"), gpu_->persistedHistory()},
            {QStringLiteral("stepMs"), refreshMs_}};
}

void SystemMonitor::seedHistory(const QVariantMap &snap) {
    if (snap.isEmpty()) return;
    const int step = qBound(250, snap.value(QStringLiteral("stepMs"), refreshMs_).toInt(), 10000);
    cpu_->seedHistory(snap.value(QStringLiteral("cpu")).toList(), step);
    mem_->seedHistory(snap.value(QStringLiteral("mem")).toList(), step);
    gpu_->seedHistory(snap.value(QStringLiteral("gpu")).toList(), step);
}

void SystemMonitor::onTick() {
    cpu_->refresh();
    mem_->refresh();
    disk_->refresh();
    net_->refresh();
    sensors_->refresh();
    processes_->refresh(); // async; applies via queued future watcher
    gpu_->refresh();
    processes_->setGpuProcessUsage(gpu_->processUsage());
    game_->refresh();

    // logind + heavy DBus work every 5 ticks
    if (++tickCount_ % 5 == 1)
        users_->refresh();

    emit ticked();
}
