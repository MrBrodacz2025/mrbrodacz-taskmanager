#include "JournalModel.h"
#include "Parsers.h"

#include <QByteArray>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>

#include <optional>
#include <QTextStream>

static QString priorityName(int p) {
    switch (p) {
    case 0: return QStringLiteral("emerg");
    case 1: return QStringLiteral("alert");
    case 2: return QStringLiteral("crit");
    case 3: return QStringLiteral("err");
    case 4: return QStringLiteral("warning");
    case 5: return QStringLiteral("notice");
    case 6: return QStringLiteral("info");
    default: return QStringLiteral("debug");
    }
}

JournalModel::JournalModel(QObject *parent) : QAbstractListModel(parent) {}

JournalModel::~JournalModel() { stopTail(); }

QHash<int, QByteArray> JournalModel::roleNames() const {
    return {
        {TimeRole, "time"}, {PriorityRole, "priority"}, {PriorityNameRole, "priorityName"},
        {UnitRole, "unit"}, {MessageRole, "message"}, {HostRole, "host"},
    };
}

QVariant JournalModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= rows_.size()) return {};
    const QVariantMap &r = rows_.at(index.row());
    switch (role) {
    case Qt::DisplayRole: return r.value(QStringLiteral("message"));
    case TimeRole: return r.value(QStringLiteral("time"));
    case PriorityRole: return r.value(QStringLiteral("priority"));
    case PriorityNameRole: return r.value(QStringLiteral("priorityName"));
    case UnitRole: return r.value(QStringLiteral("unit"));
    case MessageRole: return r.value(QStringLiteral("message"));
    case HostRole: return r.value(QStringLiteral("host"));
    }
    return {};
}

void JournalModel::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

QStringList JournalModel::journalArgs(bool json) const {
    QStringList args{QStringLiteral("--no-pager")};
    if (userOnly_) args << QStringLiteral("--user");
    args << QStringLiteral("-n") << QString::number(qBound(10, limit_, 10000));
    if (json) args << QStringLiteral("-o") << QStringLiteral("json");
    else args << QStringLiteral("-o") << QStringLiteral("short-iso");
    if (!priority_.isEmpty()) args << QStringLiteral("-p") << priority_;
    if (!unit_.isEmpty()) args << QStringLiteral("-u") << unit_;
    if (!since_.isEmpty()) args << QStringLiteral("--since") << since_;
    if (!grep_.isEmpty()) args << QStringLiteral("--grep") << grep_;
    return args;
}

// journalctl -o json quotes every field value, so QJsonValue::toDouble()/toInt() on
// them always fall back to 0 — go through QVariant to get the real numbers.
static QVariant journalField(const QJsonObject &o, const QString &key) {
    return o.value(key).toVariant();
}

// One journald JSON record → model row. Shared by the bulk read and the tail.
// The row map carries a nested "raw" field map so the detail pane can dump every
// journald field; callers split it into raw_ and drop it from the visible row.
static std::optional<QVariantMap> rowFromJsonLine(const QByteArray &line) {
    const auto obj = parsers::parseJournalJson(line);
    if (!obj) return std::nullopt;
    QVariantMap r;
    const double timestampUs = journalField(*obj, QStringLiteral("__REALTIME_TIMESTAMP")).toDouble();
    r[QStringLiteral("time")] = QDateTime::fromMSecsSinceEpoch(qint64(timestampUs / 1000.0))
                                    .toString(Qt::ISODateWithMs);
    bool prioOk = false;
    const int prio = journalField(*obj, QStringLiteral("PRIORITY")).toInt(&prioOk);
    r[QStringLiteral("priority")] = prioOk ? prio : 6;
    r[QStringLiteral("priorityName")] = priorityName(prioOk ? prio : 6);
    QString msg = obj->value(QStringLiteral("MESSAGE")).toString();
    if (msg.startsWith(QLatin1Char('@')))   // base64-encoded binary field
        msg = QString::fromUtf8(QByteArray::fromBase64(msg.mid(1).toUtf8()));
    r[QStringLiteral("message")] = msg;
    QString unit = obj->value(QStringLiteral("_SYSTEMD_UNIT")).toString();
    if (unit.isEmpty()) unit = obj->value(QStringLiteral("SYSLOG_IDENTIFIER")).toString();
    r[QStringLiteral("unit")] = unit;
    r[QStringLiteral("host")] = obj->value(QStringLiteral("_HOSTNAME")).toString();
    // Full field dump for the detail panel (stringified; arrays joined).
    QVariantMap raw;
    for (auto it = obj->constBegin(); it != obj->constEnd(); ++it)
        raw.insert(it.key(), it.value().toVariant());
    r[QStringLiteral("raw")] = raw;
    return r;
}

void JournalModel::trimRows() {
    const int cap = qBound(10, limit_, 10000);
    if (rows_.size() <= cap) return;
    const int excess = rows_.size() - cap;
    beginRemoveRows({}, 0, excess - 1);
    rows_.remove(0, excess);
    if (excess <= raw_.size()) raw_.remove(0, excess);
    endRemoveRows();
}

void JournalModel::recomputeCounts() {
    QVariantMap c{
        {QStringLiteral("emerg"), 0}, {QStringLiteral("alert"), 0},
        {QStringLiteral("crit"), 0},  {QStringLiteral("err"), 0},
        {QStringLiteral("warning"), 0}, {QStringLiteral("notice"), 0},
        {QStringLiteral("info"), 0},  {QStringLiteral("debug"), 0},
    };
    for (const auto &r : rows_) {
        const QString name = r.value(QStringLiteral("priorityName")).toString();
        c[name] = c.value(name).toInt() + 1;
    }
    prioCounts_ = c;
}

void JournalModel::appendTailLine(const QByteArray &line) {
    auto row = rowFromJsonLine(line);
    if (!row) return;
    const QVariantMap raw = row->take(QStringLiteral("raw")).toMap();
    if (busy_) setBusy(false);
    beginInsertRows({}, rows_.size(), rows_.size());
    rows_.append(*row);
    raw_.append(raw);
    endInsertRows();
    trimRows();
    recomputeCounts();
    emit rowAppended();
    emit countChanged();
}

void JournalModel::stopTail() {
    if (!tail_) return;
    tail_->disconnect(this);
    tail_->terminate();
    if (!tail_->waitForFinished(1500)) tail_->kill();
    tail_->deleteLater();
    tail_ = nullptr;
}

void JournalModel::setFollow(bool v) {
    if (follow_ == v) return;
    follow_ = v;
    emit followChanged();
    if (!follow_) { stopTail(); setBusy(false); return; }

    stopTail();
    tail_ = new QProcess(this);
    tail_->setProgram(QStringLiteral("journalctl"));
    tail_->setArguments(journalArgs(true) + QStringList{QStringLiteral("--follow")});
    tail_->setProcessChannelMode(QProcess::SeparateChannels);
    setBusy(true);

    connect(tail_, &QProcess::readyReadStandardOutput, this, [this]() {
        while (tail_ && tail_->canReadLine()) appendTailLine(tail_->readLine());
    });
    connect(tail_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (!tail_) return;
        lastError_ = e == QProcess::FailedToStart ? QStringLiteral("journalctl not found")
                                                  : tail_->errorString();
        stopTail();
        setBusy(false);
        follow_ = false;
        emit followChanged();
        emit loaded();
    });
    tail_->start();
}

void JournalModel::reload() {
    if (follow_) {          // restart the tail so new filters take effect
        setFollow(false);
        setFollow(true);
        return;
    }
    setBusy(true);
    auto *proc = new QProcess(this);
    proc->setProgram(QStringLiteral("journalctl"));
    proc->setArguments(journalArgs(true));
    proc->setProcessChannelMode(QProcess::SeparateChannels);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int, QProcess::ExitStatus) {
        setBusy(false);
        const auto out = proc->readAllStandardOutput();
        const auto err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
        QVector<QVariantMap> next, nextRaw;
        for (const auto &line : out.split('\n')) {
            auto row = rowFromJsonLine(line);
            if (!row) continue;
            nextRaw.append(row->take(QStringLiteral("raw")).toMap());
            next.append(*row);
        }
        beginResetModel();
        rows_ = std::move(next);
        raw_ = std::move(nextRaw);
        trimRows();
        recomputeCounts();
        endResetModel();
        emit countChanged();
        lastError_ = rows_.isEmpty() ? err : QString();
        emit loaded();
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        setBusy(false);
        lastError_ = proc->error() == QProcess::FailedToStart
            ? QStringLiteral("journalctl not found")
            : proc->errorString();
        emit loaded();
        proc->deleteLater();
    });
    proc->start();
}

QString JournalModel::allText() {
    QString out;
    QTextStream ts(&out);
    for (const auto &r : rows_) {
        ts << r.value(QStringLiteral("time")).toString() << QLatin1Char(' ')
           << QLatin1Char('[') << r.value(QStringLiteral("priorityName")).toString() << QLatin1Char(']')
           << QLatin1Char(' ') << r.value(QStringLiteral("unit")).toString() << QLatin1String(": ")
           << r.value(QStringLiteral("message")).toString() << QLatin1Char('\n');
    }
    return out;
}

void JournalModel::clear() {
    if (rows_.isEmpty()) return;
    beginRemoveRows({}, 0, rows_.size() - 1);
    rows_.clear();
    raw_.clear();
    endRemoveRows();
    recomputeCounts();
    emit countChanged();
}

QVariantMap JournalModel::detailAt(int row) const {
    if (row < 0 || row >= raw_.size()) return {};
    return raw_.at(row);
}

QVariantList JournalModel::sincePresets() const {
    // --since accepts relative ("1 hour ago") and absolute ("today") forms.
    static const QVariantList presets = {
        QVariantMap{{QStringLiteral("value"), QStringLiteral("5 min ago")},  {QStringLiteral("key"), QStringLiteral("5m")}},
        QVariantMap{{QStringLiteral("value"), QStringLiteral("30 min ago")}, {QStringLiteral("key"), QStringLiteral("30m")}},
        QVariantMap{{QStringLiteral("value"), QStringLiteral("1 hour ago")},  {QStringLiteral("key"), QStringLiteral("1h")}},
        QVariantMap{{QStringLiteral("value"), QStringLiteral("today")},       {QStringLiteral("key"), QStringLiteral("today")}},
        QVariantMap{{QStringLiteral("value"), QStringLiteral("yesterday")},   {QStringLiteral("key"), QStringLiteral("yesterday")}},
        QVariantMap{{QStringLiteral("value"), QStringLiteral("7 days ago")},  {QStringLiteral("key"), QStringLiteral("7d")}},
        QVariantMap{{QStringLiteral("value"), QString()},                     {QStringLiteral("key"), QStringLiteral("all")}},
    };
    return presets;
}

QString JournalModel::exportToFile(const QString &path) {
    QProcess p;
    p.setProgram(QStringLiteral("journalctl"));
    p.setArguments(journalArgs(false));
    p.start();
    if (!p.waitForStarted(4000)) return QStringLiteral("journalctl failed to start");
    if (!p.waitForFinished(30000)) { p.kill(); return QStringLiteral("journalctl timed out"); }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return QStringLiteral("Cannot write %1").arg(path);
    f.write(p.readAllStandardOutput());
    f.close();
    return {};
}
