#pragma once

#include "platform/PlatformTypes.h"

#include <QObject>
#include <QHash>
#include <QString>
#include <QStringList>

#include <functional>

class QProcess;
namespace platform { class IElevationSource; }

// Shared helper for the few operations that genuinely need elevated rights. It runs a fixed
// binary with a QStringList of arguments validated against a per-action allow-list — there is
// NO shell string interpolation, so user input can never smuggle a second command. Errors are
// returned as a readable QString in the repo's existing style (empty == success, cf.
// ProcessModel::terminate).
//
// Which program asks the person for permission, which binaries may be passed to it, and what
// to say when no agent answers are the platform's answers, taken from IElevationSource; this
// class only holds the mechanism — validation, one job at a time, and the completion signal.
// The name still says polkit because that is the launcher in use today; renaming it belongs
// with the second backend, which has to touch main.cpp anyway.
class PolkitRunner : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit PolkitRunner(QObject *parent = nullptr);
    ~PolkitRunner() override;

    using ArgValidator = std::function<bool(const QStringList &)>;
    using Action = platform::PrivilegedAction;

    // Registers (or replaces) an allow-listed action. Idempotent by id. The platform's own
    // actions are registered by the constructor; callers add the ones they need.
    void registerAction(const Action &action);
    bool hasAction(const QString &id) const;
    QStringList actions() const;

    bool busy() const { return proc_ != nullptr; }

    // Pure validation gate — returns empty on success, a readable error otherwise.
    Q_INVOKABLE QString check(const QString &id, const QStringList &args) const;

    // Validates then launches `<elevation program> <binary> <args...>` asynchronously.
    // Returns empty if the process started, or an error string (including the
    // validation failure). Emits completed() when the process finishes.
    Q_INVOKABLE QString start(const QString &id, const QStringList &args);

signals:
    void busyChanged();
    // ok == (exitCode == 0). `message` is stdout on success or stderr on failure.
    void completed(const QString &id, bool ok, const QString &message);

private:
    QHash<QString, Action> actions_;
    QProcess *proc_ = nullptr;
    QString activeId_;
    // Null only on a platform with no elevation backend, which leaves the allow-list empty.
    platform::IElevationSource *elevation_ = nullptr;
};
