// SPDX-License-Identifier: GPL-3.0-or-later

#include <QStandardPaths>
#include <QTest>

#include "commandbuilder.h"
#include "klappeconfig.h"

using namespace Qt::StringLiterals;

class CommandBuilderTest : public QObject
{
    Q_OBJECT

    CommandContext m_context{u"DP-1"_s, {u"h264"_s, u"av1"_s}, u"amd"_s, u"/run/test.sock"_s, QDateTime({2026, 12, 30}, {22, 10, 5}), {}};

    Command build() const { return buildCommand(*KlappeConfig::self(), m_context); }
    static QStringList values(const Command &command, const QString &option)
    {
        QStringList found;
        for (qsizetype i = 0; i + 1 < command.arguments.size(); ++i) {
            if (command.arguments.at(i) == option)
                found << command.arguments.at(i + 1);
        }
        return found;
    }

private Q_SLOTS:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void init()
    {
        KlappeConfig::self()->setDefaults();
        KlappeConfig::setFolder(u"/videos"_s);
    }

    void recordsPrimaryScreenByDefault()
    {
        const Command command = build();
        QVERIFY(command.error.isEmpty());
        QCOMPARE(values(command, u"-w"_s), {u"DP-1"_s});
        QCOMPARE(values(command, u"-a"_s), {u"default_output"_s});
        QCOMPARE(values(command, u"-q"_s), {u"very_high"_s});
        QCOMPARE(command.outputFile, u"/videos/Video_2026-12-30_22-10-05.mp4"_s);
        QCOMPARE(command.arguments.last(), command.outputFile);
        QVERIFY(!command.arguments.contains(u"-r"_s));
    }

    void overlay()
    {
        KlappeConfig::setShowClicks(true);
        QVERIFY(!build().usesOverlay); // No plugin
        m_context.overlayPlugin = u"/lib/klappe-overlay.so"_s;
        KlappeConfig::setPlugins({u"/other.so"_s});
        QCOMPARE(values(build(), u"-p"_s), (QStringList{u"/other.so"_s, u"/lib/klappe-overlay.so"_s}));
        QVERIFY(build().usesOverlay);
        QVERIFY(!build().preview({}).contains("klappe-overlay"_L1));
        QVERIFY(build().preview({}).contains("/other.so"_L1));
        // Nobody knows where the clicks are, but keys work everywhere.
        KlappeConfig::setSource(u"portal"_s);
        QVERIFY(!build().usesOverlay);
        KlappeConfig::setShowKeys(u"shortcuts"_s);
        QVERIFY(build().usesOverlay);
        m_context.overlayPlugin.clear();
    }

    void region()
    {
        KlappeConfig::setSource(u"region"_s);
        QVERIFY(!build().error.isEmpty());
        KlappeConfig::setRegion(u"640x480+10+20"_s);
        QVERIFY(build().error.isEmpty());
        QCOMPARE(values(build(), u"-w"_s), {u"640x480+10+20"_s});
    }

    void replay()
    {
        KlappeConfig::setMode(u"replay"_s);
        const Command command = build();
        QCOMPARE(values(command, u"-r"_s), {u"60"_s});
        QCOMPARE(values(command, u"-c"_s), {u"mp4"_s});
        QCOMPARE(values(command, u"-o"_s), {u"/videos"_s});
        QVERIFY(command.outputFile.isEmpty());
    }

    void streamTargets_data()
    {
        QTest::addColumn<QString>("service");
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("target");
        QTest::addColumn<QString>("container");
        QTest::newRow("twitch") << u"twitch"_s << QString() << u"rtmp://live.twitch.tv/app/abc"_s << u"flv"_s;
        QTest::newRow("youtube") << u"youtube"_s << QString() << u"rtmp://a.rtmp.youtube.com/live2/abc"_s << u"flv"_s;
        QTest::newRow("custom") << u"custom"_s << u"rtmp://host/live"_s << u"rtmp://host/live/abc"_s << u"flv"_s;
        QTest::newRow("whip") << u"custom"_s << u"https://host/whip/"_s << u"https://host/whip/abc"_s << u"whip"_s;
    }
    void streamTargets()
    {
        QFETCH(QString, service);
        QFETCH(QString, url);
        QFETCH(QString, target);
        QFETCH(QString, container);
        KlappeConfig::setMode(u"stream"_s);
        KlappeConfig::setStreamService(service);
        KlappeConfig::setStreamUrl(url);
        KlappeConfig::setStreamKey(u"abc"_s);
        const Command command = build();
        QVERIFY(command.error.isEmpty());
        QCOMPARE(values(command, u"-o"_s), {target});
        QCOMPARE(values(command, u"-c"_s), {container});
        QCOMPARE(values(command, u"-bm"_s), {u"cbr"_s});
    }

    void secretsStayOutOfSight()
    {
        KlappeConfig::setMode(u"stream"_s);
        QVERIFY(!build().error.isEmpty());
        KlappeConfig::setStreamKey(u"s3cret"_s);
        KlappeConfig::setAuthToken(u"t0ken"_s);
        const Command command = build();
        QCOMPARE(command.authToken, u"t0ken"_s);
        QVERIFY(!command.arguments.contains(u"t0ken"_s));
        const QString preview = command.preview(u"s3cret"_s);
        QVERIFY(!preview.contains("s3cret"_L1));
        QVERIFY(!preview.contains("-ipc"_L1));
    }

    void audioTracks()
    {
        KlappeConfig::setMicrophone(true);
        KlappeConfig::setExtraAudio({u"app:Firefox"_s});
        QCOMPARE(values(build(), u"-a"_s), {u"default_output|default_input|app:Firefox"_s});
        KlappeConfig::setSeparateTracks(true);
        QCOMPARE(values(build(), u"-a"_s), QStringList({u"default_output"_s, u"default_input"_s, u"app:Firefox"_s}));
        KlappeConfig::setDesktopAudio(false);
        KlappeConfig::setMicrophone(false);
        KlappeConfig::setExtraAudio({});
        QVERIFY(values(build(), u"-a"_s).isEmpty());
    }

    void cameraOverlay()
    {
        KlappeConfig::setCamera(u"/dev/video0"_s);
        KlappeConfig::setCameraMirror(true);
        KlappeConfig::setCameraFormat(u"1280x720@30hz|mjpeg"_s);
        QCOMPARE(values(build(), u"-w"_s),
                 {u"DP-1|/dev/video0;halign=end;valign=end;width=25%;height=25%;hflip=true;camera_width=1280;camera_height=720;camera_fps=30;pixfmt=mjpeg"_s});
    }

    void webmNeedsMatchingCodecs()
    {
        KlappeConfig::setContainer(u"webm"_s);
        QCOMPARE(values(build(), u"-k"_s), {u"av1"_s});
        QCOMPARE(values(build(), u"-ac"_s), {u"opus"_s});
        KlappeConfig::setCodec(u"h264"_s);
        QVERIFY(!build().error.isEmpty());
    }

    void constantBitrate()
    {
        KlappeConfig::setBitrateMode(u"cbr"_s);
        QCOMPARE(values(build(), u"-q"_s), {u"20000"_s});
    }

    void extraArguments()
    {
        KlappeConfig::setExtraArguments(u"-foo 'a b'"_s);
        QCOMPARE(values(build(), u"-foo"_s), {u"a b"_s});
        KlappeConfig::setExtraArguments(u"'a"_s);
        QVERIFY(!build().error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(CommandBuilderTest)
#include "commandbuildertest.moc"
