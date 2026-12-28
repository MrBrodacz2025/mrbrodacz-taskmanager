#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QStringList>

#include <functional>

class QProcess;

// Shared helper for the few operations that genuinely need root
// (docs/EXPANSION_PLAN.md §5.7). It wraps /usr/bin/pkexec with a fixed binary
// and a QStringList of arguments validated against a per-action allow-list —
// there is NO shell string interpolation, so user input can never smuggle a
// second command. Errors are returned as a readable QString in the repo's
// existing style (empty == success, cf. ProcessModel::terminate).
//
// This stage only provides the mechanism; no privileged action is wired to any
// button yet. Later stages register/enable specific actions.
class PolkitRunner : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit PolkitRunner(QObject *parent = nullptr);
    ~PolkitRunner() override;

    using ArgValidator = std::function<bool(const QStringList &)>;
    struct Action {
        QString id;         // stable key used by callers, e.g. "gpu.power.limit"
        QString binary;     // absolute path, e.g. "/usr/bin/nvidia-smi"
        QString description;// human-readable purpose shown in the polkit prompt
        ArgValidator valid; // returns true if the supplied args are allowed
    };

    // Registers (or replaces) an allow-listed action. Idempotent by id.
    void registerAction(const Action &action);
    bool hasAction(const QString &id) const;
    QStringList actions() const;

    bool busy() const { return proc_ != nullptr; }

    // Pure validation gate — returns empty on success, a readable error otherwise.
    Q_INVOKABLE QString check(const QString &id, const QStringList &args) const;

    // Validates then launches `pkexec <binary> <args...>` asynchronously.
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
};
