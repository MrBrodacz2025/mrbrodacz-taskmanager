#include "PolkitRunner.h"

#include "platform/Platform.h"
#include "platform/TelemetrySources.h"

#include <QFileInfo>
#include <QProcess>

PolkitRunner::PolkitRunner(QObject *parent) : QObject(parent) {
    elevation_ = platform::Platform::get().elevation();
    if (!elevation_) return;
    for (const auto &action : elevation_->defaultActions()) registerAction(action);
}

PolkitRunner::~PolkitRunner() {
    if (proc_ && proc_->state() != QProcess::NotRunning) {
        proc_->kill();
        proc_->waitForFinished(2000);
    }
}

void PolkitRunner::registerAction(const Action &action) {
    if (action.id.isEmpty() || action.binary.isEmpty()) return;
    actions_.insert(action.id, action);
}

bool PolkitRunner::hasAction(const QString &id) const { return actions_.contains(id); }

QStringList PolkitRunner::actions() const { return actions_.keys(); }

QString PolkitRunner::check(const QString &id, const QStringList &args) const {
    const auto it = actions_.constFind(id);
    if (it == actions_.constEnd())
        return QStringLiteral("This privileged action is not allowed (%1).").arg(id);
    if (!QFileInfo::exists(it->binary))
        return QStringLiteral("Required tool not found: %1").arg(it->binary);
    if (it->valid && !it->valid(args))
        return QStringLiteral("The arguments for '%1' were rejected by the allow-list.").arg(id);
    return {};
}

QString PolkitRunner::start(const QString &id, const QStringList &args) {
    if (proc_)
        return QStringLiteral("Another privileged operation is still running.");
    if (!elevation_)
        return QStringLiteral("Privileged execution is unavailable on this platform.");
    const QString err = check(id, args);
    if (!err.isEmpty()) return err;

    const platform::ElevationLauncher launcher = elevation_->launcher();
    const Action &a = actions_.value(id);
    auto *p = new QProcess(this);
    activeId_ = id;
    proc_ = p;
    emit busyChanged();

    connect(p, &QProcess::finished, this,
            [this, p, id](int exitCode, QProcess::ExitStatus status) {
                p->waitForFinished(-1);
                const QString out = QString::fromLocal8Bit(p->readAllStandardOutput()).trimmed();
                const QString err = QString::fromLocal8Bit(p->readAllStandardError()).trimmed();
                const bool ok = status == QProcess::NormalExit && exitCode == 0;
                emit completed(id, ok, ok ? out : (err.isEmpty() ? out : err));
                p->deleteLater();
                if (proc_ == p) proc_ = nullptr;
                activeId_.clear();
                emit busyChanged();
            });
    connect(p, &QProcess::errorOccurred, this,
            [this, p, id, launcher](QProcess::ProcessError e) {
                if (e == QProcess::FailedToStart) {
                    emit completed(id, false, QStringLiteral("Could not start %1 — %2")
                                                 .arg(launcher.name, launcher.agentHint));
                    p->deleteLater();
                    if (proc_ == p) proc_ = nullptr;
                    activeId_.clear();
                    emit busyChanged();
                }
            });

    QStringList full;
    full << a.binary << args; // <launcher> <fixed binary> <validated args...>
    p->start(launcher.path, full);
    if (p->state() == QProcess::NotRunning) {
        // start() failed synchronously; errorOccurred already reported it.
        return QStringLiteral("Failed to launch %1.").arg(launcher.name);
    }
    return {};
}
