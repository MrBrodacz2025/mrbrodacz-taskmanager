#pragma once

#include <QObject>
#include <QVariantMap>

class QTimer;
class HistoryStore;

#include "CpuCollector.h"
#include "DiskCollector.h"
#include "GameMonitor.h"
#include "GpuCollector.h"
#include "MemCollector.h"
#include "NetCollector.h"
#include "ProcessModel.h"
#include "SensorsCollector.h"
#include "UserSessionModel.h"

// Orchestrates all /proc + sysfs collectors on a dedicated worker thread so
// the GUI thread never does I/O. DBus-backed models refresh less often.
class SystemMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(CpuCollector *cpu READ cpu CONSTANT)
    Q_PROPERTY(MemCollector *mem READ mem CONSTANT)
    Q_PROPERTY(DiskCollector *disk READ disk CONSTANT)
    Q_PROPERTY(NetCollector *net READ net CONSTANT)
    Q_PROPERTY(SensorsCollector *sensors READ sensors CONSTANT)
    Q_PROPERTY(GpuCollector *gpu READ gpu CONSTANT)
    Q_PROPERTY(ProcessModel *processes READ processes CONSTANT)
    Q_PROPERTY(GameMonitor *games READ games CONSTANT)
    Q_PROPERTY(UserSessionModel *users READ users CONSTANT)
    Q_PROPERTY(HistoryStore *history READ history CONSTANT)
    Q_PROPERTY(int refreshMs READ refreshMs WRITE setRefreshMs NOTIFY refreshMsChanged)
    Q_PROPERTY(int historySeconds READ historySeconds WRITE setHistorySeconds NOTIFY historySecondsChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit SystemMonitor(QObject *parent = nullptr);
    ~SystemMonitor() override;

    CpuCollector *cpu() const { return cpu_; }
    MemCollector *mem() const { return mem_; }
    DiskCollector *disk() const { return disk_; }
    NetCollector *net() const { return net_; }
    SensorsCollector *sensors() const { return sensors_; }
    GpuCollector *gpu() const { return gpu_; }
    ProcessModel *processes() const { return processes_; }
    GameMonitor *games() const { return game_; }
    UserSessionModel *users() const { return users_; }
    HistoryStore *history() const { return history_; }
    int refreshMs() const { return refreshMs_; }
    int historySeconds() const { return historySeconds_; }
    bool running() const { return running_; }

public slots:
    void setRefreshMs(int ms);
    void setHistorySeconds(int s);
    void start();
    void stop();
    // Applies the §5.6/§5.8 history settings onto the owned HistoryStore. Called
    // once at startup and whenever the relevant Settings keys change. History is
    // additive: it never touches the in-RAM setHistorySeconds ring (D5).
    void configureHistory(bool enabled, int sampleSeconds, int retentionHours, int maxMb);
    QVariantMap historySnapshot() const;
    void seedHistory(const QVariantMap &snap);

private slots:
    void onTick(); // executes on the worker thread

signals:
    void refreshMsChanged();
    void historySecondsChanged();
    void runningChanged();
    void ticked(); // queued to GUI; used for throttled UI refreshes

private:
    CpuCollector *cpu_;
    MemCollector *mem_;
    DiskCollector *disk_;
    NetCollector *net_;
    SensorsCollector *sensors_;
    GpuCollector *gpu_;
    ProcessModel *processes_;
    GameMonitor *game_;
    UserSessionModel *users_;
    HistoryStore *history_ = nullptr;
    QTimer *timer_ = nullptr;
    int refreshMs_ = 1000;
    int historySeconds_ = 60;
    int tickCount_ = 0;
    bool running_ = false;
};
