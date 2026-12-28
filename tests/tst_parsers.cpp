// Unit tests for the pure /proc and /sys parsers (no I/O, fixture bytes only).
#include "core/Parsers.h"
#include "core/Series.h"

#include <QtTest>

class TestParsers : public QObject {
    Q_OBJECT

private slots:
    void cpuLineBasic();
    void cpuLineShort();
    void loadAvg();
    void meminfo();
    void diskstats();
    void netdev();
    void pidStatWithSpacesInComm();
    void pidIo();
    void environ();
    void desktopKeys();
    void affinityMask();
    void formatBytes();
    void seriesWindow();
};

void TestParsers::cpuLineBasic() {
    const auto t = parsers::parseCpuLine("cpu  100 20 50 800 30 5 10 15 40 8");
    QVERIFY(t.has_value());
    QCOMPARE(t->user, 100ULL);
    QCOMPARE(t->idle, 800ULL);
    QCOMPARE(t->total(), 100ULL + 20 + 50 + 800 + 30 + 5 + 10 + 15);
    // busy excludes idle/iowait and the guest columns already inside user/nice
    QCOMPARE(t->busy(), t->total() - 800 - 30 - 40 - 8);
}

void TestParsers::cpuLineShort() {
    QVERIFY(!parsers::parseCpuLine("cpu 1 2").has_value());
    QVERIFY(!parsers::parseCpuLine("intr 123").has_value());
}

void TestParsers::loadAvg() {
    const auto l = parsers::parseLoadAvg("0.52 1.10 2.35 1/1982 12345");
    QVERIFY(l.has_value());
    QCOMPARE(l->l1, 0.52);
    QCOMPARE(l->l15, 2.35);
    QVERIFY(!parsers::parseLoadAvg("bogus").has_value());
}

void TestParsers::meminfo() {
    const auto m = parsers::parseMeminfo(
        "MemTotal:       32767152 kB\n"
        "MemFree:         1234567 kB\n"
        "HugePages_Total:       0\n"
        "garbage line\n");
    QCOMPARE(m.value("MemTotal"), 32767152ULL * 1024);
    QCOMPARE(m.value("MemFree"), 1234567ULL * 1024);
    QCOMPARE(m.value("HugePages_Total"), 0ULL);
    QVERIFY(!m.contains("garbage line"));
}

void TestParsers::diskstats() {
    const auto d = parsers::parseDiskstatsLine(
        " 259       0 nvme0n1 169841 15553 13977912 119844 226561 166144 18502664 1002493 0 197076 1131685 0 0 0 0 59761 78843 0");
    QVERIFY(d.has_value());
    QCOMPARE(d->name, QStringLiteral("nvme0n1"));
    QCOMPARE(d->io.reads, 169841ULL);
    QCOMPARE(d->io.readSectors, 13977912ULL);
    QCOMPARE(d->io.writes, 226561ULL);
    QCOMPARE(d->io.writeSectors, 18502664ULL);
    QCOMPARE(d->io.msBusy, 197076ULL);
    QCOMPARE(d->io.discards, 0ULL);
    QVERIFY(!parsers::parseDiskstatsLine("259 0 nvme0n1 1 2").has_value());
}

void TestParsers::netdev() {
    const auto n = parsers::parseNetDevLine(
        "  eth0: 158269542  137929    0    0    0     0          0           0   31245678    98765      0    0    0     0  0  0");
    QVERIFY(n.has_value());
    QCOMPARE(n->name, QStringLiteral("eth0"));
    QCOMPARE(n->rxBytes, 158269542ULL);
    QCOMPARE(n->txBytes, 31245678ULL);
    QVERIFY(!parsers::parseNetDevLine("Inter-|   Receive").has_value());
}

void TestParsers::pidStatWithSpacesInComm() {
    // comm containing ") " and spaces must not shift later fields.
    QByteArray line = "4242 (weird (proc) name) S 1 4242 4242 0 -1 1077936128 "
                      "200 0 0 0 10 20 0 0 18446744073709551615 1 2 0 0 0 0 0 "
                      "0 4096 532480 13 18446744073709551615";
    // pad to >= 40 post-comm fields with dummy values
    while (line.mid(line.lastIndexOf(')') + 2).simplified().split(' ').size() < 40)
        line += " 7";
    const auto s = parsers::parsePidStat(line);
    QVERIFY(s.has_value());
    QCOMPARE(s->pid, 4242);
    QCOMPARE(s->comm, QStringLiteral("weird (proc) name"));
    QCOMPARE(s->state, QChar('S'));
    QCOMPARE(s->ppid, 1);
    QCOMPARE(s->utime, 10ULL);
    QCOMPARE(s->stime, 20ULL);
    QCOMPARE(s->nice, 1);
    QCOMPARE(s->threads, 2);
    QVERIFY(!parsers::parsePidStat("garbage").has_value());
}

void TestParsers::pidIo() {
    const auto io = parsers::parsePidIo("rchar: 12345\nwchar: 678\ndoes-not-exist: 5\n");
    QCOMPARE(io.value("rchar"), 12345ULL);
    QCOMPARE(io.value("wchar"), 678ULL);
}

void TestParsers::environ() {
    QByteArray env = QByteArray("PATH=/usr/bin") + '\0' + "STEAM_APPID=1234" + '\0' + "BROKEN" + '\0';
    const auto e = parsers::parseEnviron(env);
    QCOMPARE(e.value("PATH"), QStringLiteral("/usr/bin"));
    QCOMPARE(e.value("STEAM_APPID"), QStringLiteral("1234"));
    QCOMPARE(e.size(), 2);
}

void TestParsers::desktopKeys() {
    const QByteArray data =
        "[Desktop Entry]\n"
        "Name=Foo\n"
        "Exec=foo --bar\n"   // '=' inside value must survive
        "Hidden=true\n"
        "[Desktop Action New]\n"
        "Name=Ignored\n";
    const auto k = parsers::parseDesktopKeys(data, {"Name", "Exec", "Hidden"});
    QCOMPARE(k.value("Name"), QStringLiteral("Foo"));
    QCOMPARE(k.value("Exec"), QStringLiteral("foo --bar"));
    QCOMPARE(k.value("Hidden"), QStringLiteral("true"));
}

void TestParsers::affinityMask() {
    QCOMPARE(parsers::maskToCpuList(0b1011), (QList<int>{0, 1, 3}));
    QCOMPARE(parsers::maskToCpuList(0).size(), 0);
}

void TestParsers::formatBytes() {
    const QChar nbsp(0x00A0);
    QCOMPARE(parsers::formatBytes(512, true, 0), QStringLiteral("512") + nbsp + QStringLiteral("B"));
    QCOMPARE(parsers::formatBytes(1536, true, 1).startsWith(QStringLiteral("1.5")), true);
    QCOMPARE(parsers::formatBytes(5ULL * 1024 * 1024 * 1024, true, 1).startsWith(QStringLiteral("5.0")), true);
}

void TestParsers::seriesWindow() {
    Series s;
    s.setWindowMs(5000);
    for (int i = 0; i <= 10; ++i)
        s.push(i * 1000, double(i));
    QCOMPARE(s.size(), 6);          // keeps t >= now-5000 → 5000..10000
    QCOMPARE(s.values().front(), 5.0);
    QCOMPARE(s.values().back(), 10.0);
}

QTEST_GUILESS_MAIN(TestParsers)
#include "tst_parsers.moc"
