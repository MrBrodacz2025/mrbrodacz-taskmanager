#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QVariant>

// Autostart manager over three real sources:
//   • ~/.config/autostart          → user XDG entries (editable, deletable)
//   • /etc/xdg/autostart (+ XDG)   → system entries, overridden per-user
//   • enabled user systemd units   → started at login, toggled over D-Bus
// System files are never written to; changes always land in the user's config.
class AutostartModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int enabledCount READ enabledCount NOTIFY countChanged)
    Q_PROPERTY(int disabledCount READ disabledCount NOTIFY countChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filtersChanged)
    Q_PROPERTY(QString sourceFilter READ sourceFilter WRITE setSourceFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending WRITE setSortAscending NOTIFY sortChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY operationFinished)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1, ExecRole, CommentRole, IconRole, PathRole,
        EnabledRole, SourceRole, DeletableRole, EditableRole, UnitRole, KindRole, GenericRole
    };

    struct Entry {
        QString name, generic, exec, comment, icon, path, source, unit, kind;
        bool enabled = true;
        bool deletable = false;
        bool editable = false;
    };

    explicit AutostartModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex & = {}) const override { return view_.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int enabledCount() const { return enabledCount_; }
    int disabledCount() const { return disabledCount_; }
    QString filterText() const { return filterText_; }
    QString sourceFilter() const { return sourceFilter_; }
    QString statusFilter() const { return statusFilter_; }
    QString sortKey() const { return sortKey_; }
    bool sortAscending() const { return sortAscending_; }
    bool busy() const { return busy_; }
    QString lastError() const { return lastError_; }

public slots:
    void reload();
    void setFilterText(const QString &t);
    void setSourceFilter(const QString &s);
    void setStatusFilter(const QString &s);
    void setSortKey(const QString &k);
    void setSortAscending(bool a);

    Q_INVOKABLE QString setEnabled(int index, bool enabled);
    Q_INVOKABLE QString add(const QString &name, const QString &exec, const QString &comment,
                            const QString &icon = QString());
    Q_INVOKABLE QString updateEntry(int index, const QString &name, const QString &exec,
                                    const QString &comment, const QString &icon = QString());
    Q_INVOKABLE QString remove(int index);
    Q_INVOKABLE QString entryDetails(int index);   // path shown in the details panel
    Q_INVOKABLE bool isSystemdEntry(int index);

signals:
    void countChanged();
    void filtersChanged();
    void sortChanged();
    void busyChanged();
    void operationFinished(bool ok, const QString &message);

private:
    int src(int viewIndex) const;
    QString sourceAt(int viewIndex) const;
    void setBusy(bool b);
    void rebuildView();
    void applyCounts();
    void sortView();
    void setUnitStates(const QHash<QString, QString> &enabledUnits,
                       const QHash<QString, QString> &descriptions);
    void fetchUserUnits();
    QString writeUserOverride(const Entry &e, const QString &newName, const QString &newExec,
                              const QString &newComment, const QString &newIcon) const;

    QVector<Entry> entries_;
    QVector<int> view_;
    QHash<QString, QString> unitStates_;      // unit name → UnitFileState
    QHash<QString, QString> unitDescriptions_;
    QString filterText_, sourceFilter_, statusFilter_, sortKey_;
    int enabledCount_ = 0, disabledCount_ = 0;
    bool sortAscending_ = true;
    bool busy_ = false;
    QString lastError_;
};
