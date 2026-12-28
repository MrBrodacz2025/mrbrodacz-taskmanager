#pragma once

#include <QAbstractListModel>
#include <QVariant>
#include <QProcess>

// journald reader (journalctl -o json) with priority/text/unit filters and export.
class JournalModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool userOnly READ userOnly WRITE setUserOnly NOTIFY filterChanged)
    Q_PROPERTY(QString priority READ priority WRITE setPriority NOTIFY filterChanged)
    Q_PROPERTY(QString grep READ grep WRITE setGrep NOTIFY filterChanged)
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY filterChanged)
    Q_PROPERTY(QString since READ since WRITE setSince NOTIFY filterChanged)
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY filterChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool follow READ follow WRITE setFollow NOTIFY followChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY loaded)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // Per-priority entry counts among the currently loaded rows, for mockup 05's
    // severity cards. {"emerg":0,"alert":0,"crit":0,"err":0,"warning":0,
    // "notice":0,"info":0,"debug":0} — always complete so the UI can bind safely.
    Q_PROPERTY(QVariantMap priorityCounts READ priorityCounts NOTIFY countChanged)

public:
    enum Roles { TimeRole = Qt::UserRole + 1, PriorityRole, PriorityNameRole,
                 UnitRole, MessageRole, HostRole };

    explicit JournalModel(QObject *parent = nullptr);
    ~JournalModel() override;

    int rowCount(const QModelIndex & = {}) const override { return rows_.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool follow() const { return follow_; }
    void setFollow(bool v);
    bool userOnly() const { return userOnly_; }
    void setUserOnly(bool v) { userOnly_ = v; emit filterChanged(); }
    QString priority() const { return priority_; }
    void setPriority(const QString &v) { priority_ = v; emit filterChanged(); }
    QString grep() const { return grep_; }
    void setGrep(const QString &v) { grep_ = v; emit filterChanged(); }
    QString unit() const { return unit_; }
    void setUnit(const QString &v) { unit_ = v; emit filterChanged(); }
    QString since() const { return since_; }
    void setSince(const QString &v) { since_ = v; emit filterChanged(); }
    int limit() const { return limit_; }
    void setLimit(int v) { limit_ = v; emit filterChanged(); }
    bool busy() const { return busy_; }
    QString lastError() const { return lastError_; }
    QVariantMap priorityCounts() const { return prioCounts_; }

public slots:
    void reload();
    Q_INVOKABLE QString exportToFile(const QString &path);
    Q_INVOKABLE QString allText();          // clipboard-friendly plain dump
    Q_INVOKABLE void clear();
    // Every journald field for one row (raw __realtime/_COMM/CODE_FILE…), used by
    // mockup 05's detail panel. Returns {} for an out-of-range row.
    Q_INVOKABLE QVariantMap detailAt(int row) const;
    // Preset values for the time-range SelectField ("1h", "today"…). The value is
    // ready for --since; the label is translatable in QML.
    Q_INVOKABLE QVariantList sincePresets() const;

signals:
    void filterChanged();
    void followChanged();
    void rowAppended();
    void busyChanged();
    void loaded();
    void countChanged();

private:
    QStringList journalArgs(bool json) const;
    void setBusy(bool b);
    void stopTail();
    void appendTailLine(const QByteArray &line);
    void trimRows();

    QVector<QVariantMap> rows_;
    QVector<QVariantMap> raw_;      // parallel full journald field map per row (detail pane)
    QVariantMap prioCounts_;        // priorityName -> count over rows_
    void recomputeCounts();
    QProcess *tail_ = nullptr;
    QString priority_, grep_, unit_, since_;
    int limit_ = 500;
    bool userOnly_ = false;
    bool busy_ = false;
    bool follow_ = false;
    QString lastError_;
};
