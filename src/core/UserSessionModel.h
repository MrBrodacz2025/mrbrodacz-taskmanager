#pragma once

#include <QObject>
#include <QVariant>

class ProcessModel;

// systemd-logind users & sessions over D-Bus, enriched with per-user CPU/RAM
// aggregated from ProcessModel.
class UserSessionModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList users READ users NOTIFY usersChanged)
    Q_PROPERTY(QString currentSeat READ currentSeat NOTIFY usersChanged)

public:
    explicit UserSessionModel(QObject *parent = nullptr) : QObject(parent) {}
    void setProcessModel(ProcessModel *pm) { processModel_ = pm; }

    QVariantList users() const { return users_; }
    QString currentSeat() const { return currentSeat_; }

public slots:
    void refresh();

signals:
    void usersChanged();

private:
    QVariantList users_;
    QString currentSeat_;
    ProcessModel *processModel_ = nullptr;
};
