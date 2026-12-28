#include "UserSessionModel.h"
#include "ProcessModel.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusArgument>
#include <QDBusVariant>
#include <QDBusObjectPath>
#include <QDBusMetaType>
#include <unistd.h>

// logind replies use struct arrays (a(uso), a(so)) which Qt only demarshalls
// reliably through registered metatypes + QDBusReply conversion (6.12).
namespace {
struct LoginUserInfo { // ListUsers element, signature a(uso)
    quint32 uid = 0;
    QString name;
    QDBusObjectPath path;
};
struct SessionRef { // User.Sessions element, signature a(so)
    QString id;
    QDBusObjectPath path;
};
struct SeatRef { // Session.Seat element, signature (so) on systemd 258
    QString name;
    QDBusObjectPath path;
};

QDBusArgument &operator>>(const QDBusArgument &a, LoginUserInfo &u) {
    a.beginStructure();
    a >> u.uid >> u.name >> u.path;
    a.endStructure();
    return const_cast<QDBusArgument &>(a);
}
QDBusArgument &operator>>(const QDBusArgument &a, SessionRef &s) {
    a.beginStructure();
    a >> s.id >> s.path;
    a.endStructure();
    return const_cast<QDBusArgument &>(a);
}
QDBusArgument &operator>>(const QDBusArgument &a, SeatRef &s) {
    a.beginStructure();
    a >> s.name >> s.path;
    a.endStructure();
    return const_cast<QDBusArgument &>(a);
}
// qDBusRegisterMetaType instantiates both directions; we only ever read.
QDBusArgument &operator<<(QDBusArgument &a, const LoginUserInfo &u) {
    a.beginStructure();
    a << u.uid << u.name << u.path;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const SessionRef &s) {
    a.beginStructure();
    a << s.id << s.path;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const SeatRef &s) {
    a.beginStructure();
    a << s.name << s.path;
    a.endStructure();
    return a;
}
} // namespace

Q_DECLARE_METATYPE(LoginUserInfo)
Q_DECLARE_METATYPE(SessionRef)
Q_DECLARE_METATYPE(SeatRef)

static void registerDBusTypes() {
    static bool done = false;
    if (done) return;
    qRegisterMetaType<LoginUserInfo>("LoginUserInfo");
    qRegisterMetaType<SessionRef>("SessionRef");
    qRegisterMetaType<SeatRef>("SeatRef");
    qDBusRegisterMetaType<LoginUserInfo>();
    qDBusRegisterMetaType<SessionRef>();
    qDBusRegisterMetaType<SeatRef>();
    qDBusRegisterMetaType<QList<LoginUserInfo>>();
    qDBusRegisterMetaType<QList<SessionRef>>();
    qDBusRegisterMetaType<QList<SeatRef>>();
    done = true;
}

static QVariant rawProp(QDBusInterface &props, const QString &ifaceName, const QString &prop) {
    const QDBusMessage m = props.call(QStringLiteral("Get"), ifaceName, prop);
    if (m.type() != QDBusMessage::ReplyMessage || m.arguments().isEmpty())
        return {};
    return m.arguments().at(0).value<QDBusVariant>().variant();
}

static bool isArg(const QVariant &v) {
    return v.metaType() == QMetaType::fromType<QDBusArgument>();
}

static QString strProp(QDBusInterface &props, const QString &ifaceName, const QString &prop) {
    QVariant v = rawProp(props, ifaceName, prop);
    if (isArg(v)) { QString s; v.value<QDBusArgument>() >> s; return s; }
    return v.toString();
}

static bool boolProp(QDBusInterface &props, const QString &ifaceName, const QString &prop) {
    QVariant v = rawProp(props, ifaceName, prop);
    if (isArg(v)) { bool b = false; v.value<QDBusArgument>() >> b; return b; }
    return v.toBool();
}

static uint uintProp(QDBusInterface &props, const QString &ifaceName, const QString &prop) {
    QVariant v = rawProp(props, ifaceName, prop);
    if (isArg(v)) { uint u = 0; v.value<QDBusArgument>() >> u; return u; }
    return v.toUInt();
}

static QString pathTail(const QString &objPath) {
    if (objPath.isEmpty() || objPath == QLatin1String("/")) return {};
    return objPath.section(QLatin1Char('/'), -1);
}

// Seat is (so) on current systemd and plain o historically; normalise to a name.
static QString seatNameOf(const QVariant &in) {
    if (in.metaType() == QMetaType::fromType<QDBusObjectPath>())
        return pathTail(in.value<QDBusObjectPath>().path());
    if (!isArg(in))
        return in.toString();
    QDBusArgument a = in.value<QDBusArgument>();
    if (a.currentType() == QDBusArgument::StructureType) {
        SeatRef sr;
        a >> sr;
        if (!sr.name.isEmpty()) return sr.name;
        return pathTail(sr.path.path());
    }
    QDBusObjectPath p;
    a >> p;
    if (!p.path().isEmpty()) return pathTail(p.path());
    QString s;
    a = in.value<QDBusArgument>();
    a >> s;
    return s;
}

void UserSessionModel::refresh() {
    if (!QDBusConnection::systemBus().isConnected()) {
        if (users_.isEmpty()) return;
        users_.clear();
        emit usersChanged();
        return;
    }
    registerDBusTypes();
    QDBusInterface mgr(QStringLiteral("org.freedesktop.login1"),
                       QStringLiteral("/org/freedesktop/login1"),
                       QStringLiteral("org.freedesktop.login1.Manager"),
                       QDBusConnection::systemBus());

    QVariantList out;
    QString mySeat;

    // uid → aggregated usage
    QHash<uid_t, double> cpuByUid;
    QHash<uid_t, qint64> rssByUid, cntByUid;
    if (processModel_) {
        for (const auto &r : processModel_->rows()) {
            cpuByUid[r.uid] += r.cpu;
            rssByUid[r.uid] += r.rss;
            cntByUid[r.uid] += 1;
        }
    }
    const uid_t myUid = getuid();

    // NB: QDBusReply conversion works; arguments().value<QList<T>>() does not
    // with unregistered-at-message-time container converters (verified 6.12).
    const QDBusReply<QList<LoginUserInfo>> usersRep = mgr.call(QStringLiteral("ListUsers"));
    if (!usersRep.isValid()) return;
    const QList<LoginUserInfo> users = usersRep.value();

    const QString userIface = QStringLiteral("org.freedesktop.login1.User");
    const QString sessionIface = QStringLiteral("org.freedesktop.login1.Session");
    const QString propsIface = QStringLiteral("org.freedesktop.DBus.Properties");
    const QString service = QStringLiteral("org.freedesktop.login1");

    for (const auto &info : users) {
        QVariantMap u;
        u[QStringLiteral("uid")] = info.uid;
        u[QStringLiteral("name")] = info.name;
        u[QStringLiteral("self")] = info.uid == myUid;

        QDBusInterface props(service, info.path.path(), propsIface, QDBusConnection::systemBus());
        u[QStringLiteral("state")] = strProp(props, userIface, QStringLiteral("State"));

        QVariantList sessions;
        const QVariant sessionsVar = rawProp(props, userIface, QStringLiteral("Sessions"));
        QList<SessionRef> refs;
        if (isArg(sessionsVar)) {
            QDBusArgument a = sessionsVar.value<QDBusArgument>();
            if (a.currentType() == QDBusArgument::ArrayType)
                a >> refs;
        }
        for (const auto &ref : refs) {
            QDBusInterface sProps(service, ref.path.path(), propsIface, QDBusConnection::systemBus());
            QVariantMap sess;
            const QString id = strProp(sProps, sessionIface, QStringLiteral("Id"));
            sess[QStringLiteral("id")] = id.isEmpty() ? ref.id : id;
            sess[QStringLiteral("class")] = strProp(sProps, sessionIface, QStringLiteral("Class"));
            sess[QStringLiteral("type")] = strProp(sProps, sessionIface, QStringLiteral("Type"));
            sess[QStringLiteral("service")] = strProp(sProps, sessionIface, QStringLiteral("Service"));
            const bool active = boolProp(sProps, sessionIface, QStringLiteral("Active"));
            sess[QStringLiteral("active")] = active;
            sess[QStringLiteral("remote")] = boolProp(sProps, sessionIface, QStringLiteral("Remote"));
            sess[QStringLiteral("desktop")] = strProp(sProps, sessionIface, QStringLiteral("Desktop"));
            sess[QStringLiteral("display")] = strProp(sProps, sessionIface, QStringLiteral("Display"));
            sess[QStringLiteral("vt")] = uintProp(sProps, sessionIface, QStringLiteral("VTNr"));
            const QString seat = seatNameOf(rawProp(sProps, sessionIface, QStringLiteral("Seat")));
            sess[QStringLiteral("seat")] = seat;
            sess[QStringLiteral("state")] = strProp(sProps, sessionIface, QStringLiteral("State"));
            if (active && info.uid == myUid && !seat.isEmpty())
                mySeat = seat;
            sessions.append(sess);
        }
        u[QStringLiteral("sessions")] = sessions;

        u[QStringLiteral("cpu")] = cpuByUid.value(info.uid, 0.0);
        u[QStringLiteral("rss")] = quint64(rssByUid.value(info.uid, 0));
        u[QStringLiteral("processCount")] = int(cntByUid.value(info.uid, 0));
        out.append(u);
    }

    users_ = out;
    currentSeat_ = mySeat;
    emit usersChanged();
}
