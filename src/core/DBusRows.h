#pragma once

#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QList>
#include <QMetaType>

// systemd's struct-array replies come back as a raw QDBusArgument, and QVariant::toList()
// on that is silently empty, so the rows have to be declared and registered as D-Bus
// metatypes — the same approach UserSessionModel uses for logind. Streaming an unregistered
// reply by hand instead triggers Qt's "write from a read-only object" warning per field.

// org.freedesktop.systemd1.Manager.ListUnits -> a(ssssssouso)
// Name, Description, LoadState, ActiveState, SubState, UnitFile, ObjectPath, Index,
// Following (unit name), FollowingObjectPath
struct SystemdUnitRow {
    QString name, description, load, active, sub, unitFile;
    QDBusObjectPath objectPath;
    uint index = 0;
    QString following;
    QDBusObjectPath followingPath;
};

// org.freedesktop.systemd1.Manager.ListUnitFiles -> a(ss)
// unit file path, "enabled"/"static"/"masked"/"generated-runtime"/… state
struct SystemdUnitFileRow {
    QString path;   // absolute location of the unit file
    QString state;  // enabled / static / masked / generated / …
};

Q_DECLARE_METATYPE(SystemdUnitRow)
Q_DECLARE_METATYPE(SystemdUnitFileRow)

inline QDBusArgument &operator>>(const QDBusArgument &a, SystemdUnitRow &r) {
    a.beginStructure();
    a >> r.name >> r.description >> r.load >> r.active >> r.sub >> r.unitFile
      >> r.objectPath >> r.index >> r.following >> r.followingPath;
    a.endStructure();
    return const_cast<QDBusArgument &>(a);
}
inline QDBusArgument &operator>>(const QDBusArgument &a, SystemdUnitFileRow &r) {
    a.beginStructure();
    a >> r.path >> r.state;
    a.endStructure();
    return const_cast<QDBusArgument &>(a);
}
// qDBusRegisterMetaType instantiates both directions; the app never writes units.
inline QDBusArgument &operator<<(QDBusArgument &a, const SystemdUnitRow &r) {
    a.beginStructure();
    a << r.name << r.description << r.load << r.active << r.sub << r.unitFile
      << r.objectPath << r.index << r.following << r.followingPath;
    a.endStructure();
    return a;
}
inline QDBusArgument &operator<<(QDBusArgument &a, const SystemdUnitFileRow &r) {
    a.beginStructure();
    a << r.path << r.state;
    a.endStructure();
    return a;
}

inline void registerSystemdRowTypes() {
    static bool done = false;
    if (done) return;
    qRegisterMetaType<SystemdUnitRow>("SystemdUnitRow");
    qRegisterMetaType<SystemdUnitFileRow>("SystemdUnitFileRow");
    qDBusRegisterMetaType<SystemdUnitRow>();
    qDBusRegisterMetaType<SystemdUnitFileRow>();
    qDBusRegisterMetaType<QList<SystemdUnitRow>>();
    qDBusRegisterMetaType<QList<SystemdUnitFileRow>>();
    done = true;
}
