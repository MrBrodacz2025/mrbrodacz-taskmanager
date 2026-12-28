#include "PolkitRunner.h"

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {

QString pkexecPath() {
    const QString found = QStandardPaths::findExecutable(QStringLiteral("pkexec"));
    return found.isEmpty() ? QStringLiteral("/usr/bin/pkexec") : found;
}

// Package-name shaped token: no path separators, no leading dash (option
// smuggling), limited charset. Used by the dnf allow-list entries.
bool isPackageName(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9._+][-A-Za-z0-9._+]*$"));
    return re.match(s).hasMatch();
}

} // namespace

PolkitRunner::PolkitRunner(QObject *parent) : QObject(parent) {
    // Allow-list seeded from §5.7. Nothing is wired to a control yet; later
    // stages call start() for these (or register their own actions).
    registerAction({QStringLiteral("gpu.power.limit"), QStringLiteral("/usr/bin/nvidia-smi"),
                    QStringLiteral("Set the GPU power limit"),
                    [](const QStringList &a) {
                        // exactly: -pl <integer>
                        return a.size() == 2 && a.at(0) == QLatin1String("-pl")
                               && QRegularExpression(QStringLiteral("^[0-9]+$")).match(a.at(1)).hasMatch();
                    }});
    registerAction({QStringLiteral("dnf.upgrade.security"), QStringLiteral("/usr/bin/dnf"),
                    QStringLiteral("Install security updates"),
                    [](const QStringList &a) {
                        if (a.isEmpty() || a.at(0) != QLatin1String("upgrade")) return false;
                        for (int i = 1; i < a.size(); ++i)
                            if (a.at(i) != QLatin1String("--security") && !isPackageName(a.at(i)))
                                return false;
                        return true;
                    }});
    registerAction({QStringLiteral("dnf.remove"), QStringLiteral("/usr/bin/dnf"),
                    QStringLiteral("Remove packages"),
                    [](const QStringList &a) {
                        if (a.size() < 2 || a.at(0) != QLatin1String("remove")) return false;
                        for (int i = 1; i < a.size(); ++i)
                            if (!isPackageName(a.at(i))) return false;
                        return true;
                    }});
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
    const QString err = check(id, args);
    if (!err.isEmpty()) return err;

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
            [this, p, id](QProcess::ProcessError e) {
                if (e == QProcess::FailedToStart) {
                    emit completed(id, false,
                        QStringLiteral("Could not start pkexec — is a polkit agent running?"));
                    p->deleteLater();
                    if (proc_ == p) proc_ = nullptr;
                    activeId_.clear();
                    emit busyChanged();
                }
            });

    QStringList full;
    full << a.binary << args; // pkexec <fixed binary> <validated args...>
    p->start(pkexecPath(), full);
    if (p->state() == QProcess::NotRunning) {
        // start() failed synchronously; errorOccurred already reported it.
        return QStringLiteral("Failed to launch pkexec.");
    }
    return {};
}
