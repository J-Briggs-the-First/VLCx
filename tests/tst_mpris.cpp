// D-Bus integration: VLCx's MPRIS 2 service and org.vlcx.VLCx, called over a real session bus.
// ctest runs this under `dbus-run-session`, so it never touches the desktop's own bus.

#include "engine/VlcPlayer.h"
#include "platform/Mpris.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusVariant>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class Recorder : public QObject {
    Q_OBJECT
public:
    QList<QVariantMap> changes;
    QList<qlonglong> seeks;
public slots:
    void propertiesChanged(const QString &, const QVariantMap &changed, const QStringList &) { changes.append(changed); }
    void seeked(qlonglong us) { seeks.append(us); }
};

class TestMpris : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QString m_clip;

    static QVariant prop(QDBusInterface &props, const QString &iface, const QString &name)
    {
        const QDBusReply<QDBusVariant> r = props.call(QStringLiteral("Get"), iface, name);
        return r.isValid() ? r.value().variant() : QVariant();
    }

private slots:
    void initTestCase()
    {
        qputenv("VLCX_VLC_ARGS", "--vout=dummy --aout=dummy");
        if (!QDBusConnection::sessionBus().isConnected())
            QSKIP("no session bus (run under dbus-run-session)");
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            QSKIP("ffmpeg not found");
        m_clip = m_dir.filePath("clip.mp3");   // ID3 tags: title, artist, album
        QProcess p;
        p.start(ffmpeg, { "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=frequency=330", "-t", "20", "-c:a", "libmp3lame",
                          "-metadata", "title=Bus Song", "-metadata", "artist=The Seek Bars", "-metadata", "album=Night Drive", m_clip });
        QVERIFY(p.waitForFinished(60000) && p.exitCode() == 0);
    }

    void playerOverTheBus()
    {
        VlcPlayer player;
        Mpris mpris;
        mpris.setPlayer(&player);
        mpris.componentComplete();
        QVERIFY(mpris.registered());
        QCOMPARE(mpris.serviceName(), QStringLiteral("org.mpris.MediaPlayer2.vlcx"));

        QDBusConnection bus = QDBusConnection::sessionBus();
        const QString svc = mpris.serviceName(), path = QStringLiteral("/org/mpris/MediaPlayer2");
        QDBusInterface root(svc, path, "org.mpris.MediaPlayer2", bus);
        QDBusInterface ctl(svc, path, "org.mpris.MediaPlayer2.Player", bus);
        QDBusInterface props(svc, path, "org.freedesktop.DBus.Properties", bus);
        QDBusInterface vlcx(svc, path, "org.vlcx.VLCx", bus);
        QVERIFY(root.isValid() && ctl.isValid() && props.isValid() && vlcx.isValid());
        Recorder rec;
        QVERIFY(bus.connect(svc, path, "org.freedesktop.DBus.Properties", "PropertiesChanged", &rec,
                            SLOT(propertiesChanged(QString, QVariantMap, QStringList))));
        QVERIFY(bus.connect(svc, path, "org.mpris.MediaPlayer2.Player", "Seeked", &rec, SLOT(seeked(qlonglong))));

        QCOMPARE(prop(props, "org.mpris.MediaPlayer2", "Identity").toString(), QStringLiteral("VLCx"));
        QCOMPARE(prop(props, "org.mpris.MediaPlayer2", "DesktopEntry").toString(), QStringLiteral("org.vlcx.VLCx"));
        QCOMPARE(prop(props, "org.mpris.MediaPlayer2.Player", "PlaybackStatus").toString(), QStringLiteral("Stopped"));

        // Open over the bus, then the desktop sees it play, with its tags and length.
        ctl.call("OpenUri", QUrl::fromLocalFile(m_clip).toString());
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(prop(props, "org.mpris.MediaPlayer2.Player", "PlaybackStatus").toString(), QStringLiteral("Playing"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(std::any_of(rec.changes.cbegin(), rec.changes.cend(), [](const QVariantMap &m) {
            return m.value("PlaybackStatus").toString() == QLatin1String("Playing"); }), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(player.length() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(mpris.metadata().value("xesam:title").toString() == QLatin1String("Bus Song"), 5000);
        QCOMPARE(mpris.metadata().value("xesam:artist").toStringList(), QStringList { "The Seek Bars" });
        QVERIFY(mpris.metadata().value("mpris:length").toLongLong() > 15'000'000);   // µs

        // Pause, play, seek, position.
        ctl.call("PlayPause");
        QTRY_VERIFY_WITH_TIMEOUT(!player.playing(), 5000);
        QCOMPARE(prop(props, "org.mpris.MediaPlayer2.Player", "PlaybackStatus").toString(), QStringLiteral("Paused"));
        ctl.call("Play");
        QTRY_VERIFY_WITH_TIMEOUT(player.playing(), 5000);
        ctl.call("Seek", qlonglong(5'000'000));
        QTRY_VERIFY_WITH_TIMEOUT(!rec.seeks.isEmpty(), 3000);
        QVERIFY(player.time() >= 4000);
        const QString track = mpris.metadata().value("mpris:trackid").value<QDBusObjectPath>().path();
        ctl.call("SetPosition", QVariant::fromValue(QDBusObjectPath(track)), qlonglong(12'000'000));
        QTRY_VERIFY_WITH_TIMEOUT(player.time() >= 11500 && player.time() < 14000, 3000);
        QVERIFY(prop(props, "org.mpris.MediaPlayer2.Player", "Position").toLongLong() >= 11'500'000);

        // Volume, shuffle and repeat are properties the desktop can set.
        props.call("Set", "org.mpris.MediaPlayer2.Player", "Volume", QVariant::fromValue(QDBusVariant(0.4)));
        QTRY_COMPARE_WITH_TIMEOUT(player.volume(), 40, 3000);
        props.call("Set", "org.mpris.MediaPlayer2.Player", "LoopStatus", QVariant::fromValue(QDBusVariant(QStringLiteral("Track"))));
        QTRY_COMPARE_WITH_TIMEOUT(player.loopMode(), QStringLiteral("one"), 3000);
        props.call("Set", "org.mpris.MediaPlayer2.Player", "Shuffle", QVariant::fromValue(QDBusVariant(true)));
        QTRY_VERIFY_WITH_TIMEOUT(player.shuffle(), 3000);

        // VLCx's own interface: commands that need the window arrive as signals; Info tells what's playing.
        QSignalSpy commands(&mpris, &Mpris::commandRequested);
        vlcx.call("VolumeUp");
        vlcx.call("Bookmark");
        QTRY_COMPARE_WITH_TIMEOUT(commands.count(), 2, 3000);
        QCOMPARE(commands.at(0).at(0).toString(), QStringLiteral("volume-up"));
        QCOMPARE(commands.at(1).at(0).toString(), QStringLiteral("bookmark"));
        vlcx.call("Jump", -10);
        QTRY_VERIFY_WITH_TIMEOUT(player.time() < 5000, 3000);
        const QDBusReply<QVariantMap> info = vlcx.call("Info");
        QVERIFY(info.isValid());
        QCOMPARE(info.value().value("title").toString(), QStringLiteral("Bus Song"));
        QCOMPARE(info.value().value("kind").toString(), QStringLiteral("audio"));
        QCOMPARE(info.value().value("album").toString(), QStringLiteral("Night Drive"));
        QCOMPARE(info.value().value("status").toString(), QStringLiteral("Playing"));
        QSignalSpy raise(&mpris, &Mpris::raiseRequested);
        root.call("Raise");
        QTRY_COMPARE_WITH_TIMEOUT(raise.count(), 1, 3000);

        ctl.call("Stop");
        QTRY_COMPARE_WITH_TIMEOUT(prop(props, "org.mpris.MediaPlayer2.Player", "PlaybackStatus").toString(), QStringLiteral("Stopped"), 5000);

        // Switched off in Settings: gone from the bus.
        mpris.setEnabled(false);
        QVERIFY(!mpris.registered());
        QVERIFY(!bus.interface()->isServiceRegistered(svc).value());
    }
};

QTEST_GUILESS_MAIN(TestMpris)
#include "tst_mpris.moc"
