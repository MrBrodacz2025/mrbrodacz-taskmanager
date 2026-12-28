// Value types shared by the collectors and the platform backends. They are the
// vocabulary of the abstraction: a backend converts whatever its OS offers into
// these structs, and a collector never learns where the number came from.
//
// Every field is optional-by-type. A platform that cannot report something leaves
// it nullopt, which is what makes the UI show "—" instead of a zero it never
// measured — the rule the whole application follows for unavailable data.
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <QVariantMap>
#include <QVector>

#include <functional>
#include <optional>

class QObject;

namespace platform {

// CPU time in the kernel's own split. `total()` and `busy()` keep the Linux
// accounting rules (guest time is already inside user/nice, so it is subtracted
// again) because every collector computes percentages from them.
struct CpuTicks {
    quint64 user = 0, nice = 0, system = 0, idle = 0, iowait = 0,
            irq = 0, softirq = 0, steal = 0, guest = 0, guestNice = 0;

    quint64 total() const { return user + nice + system + idle + iowait + irq + softirq + steal; }
    quint64 busy() const { return total() - idle - iowait - guest - guestNice; }
};

// One instant of load: the aggregate plus one entry per logical CPU, indexed by
// the OS's own cpu number. `cores` stays empty on a platform that reports only a
// single figure, in which case the collector publishes no per-core rows at all.
struct CpuLoadSample {
    CpuTicks aggregate;
    QVector<CpuTicks> cores;
};

struct LoadAverage {
    double l1 = 0.0, l5 = 0.0, l15 = 0.0;
};

// Frequency of one logical CPU in MHz, nullopt when the OS hides it (a guest
// without cpufreq, or a platform with no such concept at all).
struct CoreClocks {
    std::optional<double> currentMHz;
    std::optional<double> maxMHz;
};

// Facts that do not change while the process runs, read once at startup.
struct CpuIdentity {
    QString model;
    int threadsPerCore = 0;
    int l3KiB = 0;
    double baseMHz = 0.0;
    bool virtualization = false;
};

// Memory in bytes. `available` is what the OS would give a new allocation without
// swapping, so `total - available` is the figure the UI shows as used; `cached`
// already includes whatever the OS counts as reclaimable.
struct MemoryCounters {
    std::optional<quint64> total;
    std::optional<quint64> available;
    std::optional<quint64> cached;
    std::optional<quint64> buffers;
    std::optional<quint64> shared;
    std::optional<quint64> swapTotal;
    std::optional<quint64> swapFree;
};

// Compressed swap in RAM (zram on Linux, a compressed page file elsewhere).
// `present` is false when there is no such device, which is different from a
// device that exists and holds nothing.
struct CompressedSwap {
    bool present = false;
    quint64 totalBytes = 0;
    quint64 usedBytes = 0;
};

// One instant of block-device I/O. `readSectors`/`writeSectors` are in the OS's own
// sector unit (512 bytes on Linux) and `msBusy` is cumulative, so a collector turns
// them into rates by differencing against its own previous sample.
struct DiskCounters {
    QString name;
    quint64 readSectors = 0;
    quint64 writeSectors = 0;
    quint64 msBusy = 0;
};

// What a drive is, as opposed to how busy it is. `typeName` is the bus name the UI
// prints, `tempC` stays nullopt on a disk whose sensor is not exposed, and `mounts`
// is empty for a drive that holds nothing the system has mounted.
struct DiskIdentity {
    QString name;
    QString model;
    QString typeName;
    bool rotational = false;
    quint64 sizeBytes = 0;
    QStringList mounts;
    std::optional<double> tempC;
};

// The access point a wireless card is holding, as the desktop's own network service
// reports it. `ssid` may be empty for a hidden network, and both optionals stay empty
// when the service lists no access point — the UI prints "—" for those, never channel
// zero at zero percent.
struct WifiAssociation {
    QString ssid;
    std::optional<unsigned> freqMhz;
    std::optional<unsigned> strength;
};

// One network interface: cumulative byte counters plus what kind of link it is.
// Loopback is not reported at all — a card counting its own traffic is not traffic.
// `state` carries the lowercase word the UI already prints ("up", "down", "dormant"),
// so a backend translates its own enum rather than teaching the interface layer about
// it. `linkQuality` and `signalDbm` are the driver's legacy reporting scale; a modern
// stack that only knows strength through the network service leaves them empty.
struct NetInterface {
    QString name;
    quint64 rxBytes = 0;
    quint64 txBytes = 0;
    bool wireless = false;
    QString state;
    std::optional<double> speedMbps;
    std::optional<int> linkQuality;
    std::optional<int> signalDbm;
    std::optional<WifiAssociation> association;
};

// One temperature as the platform reports it. `id` is a key the backend picks and keeps
// stable across ticks, because the collector caches a min/max per id; `kind` is the group
// the UI sorts and picks the CPU reading out of, and `label` is the string it prints.
// A backend with nothing to classify uses "motherboard".
struct TemperatureReading {
    QString id;
    QString chip;
    QString label;
    QString kind;
    double valueC = 0;
};

// A tachometer input. Only a header that actually reports rotation belongs here: a fan
// node reading 0 is an empty header, and listing it would show a stopped fan that the
// machine does not have.
struct FanReading {
    QString id;
    QString chip;
    QString label;
    double rpm = 0;
};

// CPU package power. `watts` is empty unless a meter was read, and the two flags say
// why: a meter that exists but cannot be opened is a permissions problem the UI can
// explain, while no meter at all is a machine that does not report one.
struct CpuPower {
    std::optional<double> watts;
    bool meterPresent = false;
    bool meterReadable = false;
};

// A graphics adapter the platform can see on its own, without NVML. `vendor` is the
// lowercase name the UI matches on ("amd", "intel", "nvidia"); the six metrics the charts
// plot are optional here and become the collector's -1 "not reported" sentinel there, so a
// platform that cannot measure something never contributes a plausible zero. `backend` is
// the string the page prints to say which interface answered.
struct GpuCard {
    QString card;
    QString vendor;
    QString pciSlot;
    QString name;
    QString backend;
    QString driver;
    std::optional<double> utilization;
    std::optional<double> memUtilization;
    std::optional<double> temperatureC;
    std::optional<double> powerWatts;
    std::optional<double> powerMinLimit;
    std::optional<double> powerMaxLimit;
    std::optional<double> vramUsed;
    std::optional<double> vramTotal;
    std::optional<double> gpuClock;
    std::optional<double> memClock;
    std::optional<double> maxClock;
};

// One process as the operating system reports it: raw counters, no rates and no
// percentages. The collector owns the delta maths because it owns the previous snapshot and
// knows how long the tick was, so a backend that filled in a computed value would be
// guessing at both. `affinity` is the "0-7,12" list the page prints, or empty where the
// platform has no notion of pinning a task to numbered cores.
struct ProcessSample {
    int pid = 0;
    int ppid = 0;
    int uid = 0;
    int nice = 0;
    int threads = 0;
    QString comm;
    QString exe;
    QString cmdline;
    QString user;
    QString affinity;
    char state = '?';
    quint64 cpuTicks = 0;
    quint64 startTimeTicks = 0;
    qint64 rssPages = 0;
    quint64 vsizeBytes = 0;
    quint64 ioReadTotal = 0;
    quint64 ioWriteTotal = 0;
    // false means the platform does not account disk I/O per process at all, which the
    // table renders as the §4 "—" rather than as a process that reads nothing.
    bool ioAvailable = false;
};

// A whole-table read plus the machine constants that turn its counters into rates. They
// travel together on purpose: a tick count means nothing without the frequency it was
// counted at and the aggregate it is a share of.
struct ProcessTableSample {
    QVector<ProcessSample> processes;
    quint64 totalCpuTicks = 0;
    double uptimeSeconds = 0;
    qint64 ticksPerSecond = 0;
    qint64 pageSizeKb = 0;
    quint64 memoryTotalKb = 0;
};

// A filesystem worth watching for free space. Which mounts qualify is a platform question
// — a compressed image, a ram disk or an overlay cannot run out of space in any way the user
// could act on — so the backend filters them and hands over only what a person would call
// a drive. `path` is what the message names.
struct UserFilesystem {
    QString path;
    quint64 totalBytes = 0;
    quint64 availBytes = 0;
};

// One desktop notification. `urgency` is the freedesktop scale (0 low, 1 normal,
// 2 critical); a backend whose toolkit names severities differently maps it locally.
struct Notification {
    QString title;
    QString body;
    int urgency = 1;
};

// One operation the app may ask the system to run with elevated rights: the absolute
// binary plus the argument shape the platform is prepared to pass through it. Nothing here
// is a shell string, so an argument can never smuggle a second command, and `valid` belongs
// to the action rather than the caller — a caller cannot widen it with different arguments.
struct PrivilegedAction {
    QString id;          // stable key callers use, e.g. "gpu.power.limit"
    QString binary;      // absolute path, e.g. "/usr/bin/nvidia-smi"
    QString description; // purpose the platform shows when it asks for the password
    std::function<bool(const QStringList &)> valid;
};

// How this platform asks a person for elevation. `name` is what an error message calls the
// program, `path` is what gets executed, and `agentHint` finishes the sentence about what to
// check when the prompt never appeared — a detail only the platform can know.
struct ElevationLauncher {
    QString name;
    QString path;
    QString agentHint;
};

// A unit as the service manager lists it. The state fields carry the manager's own words
// ("active", "reloading", "dead", "failed"), which the table keys its colouring, sorting and
// filters on; a backend whose service controller speaks a different vocabulary maps to it here
// so the model has one set of strings to compare against.
struct ServiceUnit {
    QString name;
    QString description;
    QString loadState;
    QString activeState;
    QString subState;
    QString objectPath;
};

// A unit file the manager would start at boot. Which files qualify — installed rather than
// generated, a real service rather than a template needing an instance — is the manager's
// question, so the backend answers it and the model only shows the name and `state`.
struct ServiceCandidate {
    QString name;
    QString state;
};

// Everything the list needs about each unit in one reply: the loaded units, the boot state of
// every unit file by name (for the column, including units that are not loaded), the
// boot-enabled candidates, and `error` — the message to show instead of a table.
struct ServiceListing {
    QVector<ServiceUnit> units;
    QHash<QString, QString> fileStates;
    QVector<ServiceCandidate> bootCandidates;
    QString error;
};

// Per-unit numbers for the running services. `memoryBytes` is -1 when the manager does not
// account for the unit at all, and `startedUs` is wall-clock microseconds, 0 when unknown.
struct ServiceCounters {
    qint64 pid = 0;
    qint64 memoryBytes = -1;
    qint64 startedUs = 0;
};

// The static side of a unit, read when one is selected.
struct ServiceUnitInfo {
    QString fragment;
    QString loadState;
    QString following;
    std::optional<QString> unitFileState;
};

// What the app can ask a unit to do. Every value exists on any service manager worth the
// name; the backend decides which call and which arguments express it.
enum class UnitAction { Start, Stop, Restart, Enable, Disable };

} // namespace platform
