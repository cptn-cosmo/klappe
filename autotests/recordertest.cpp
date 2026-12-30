// SPDX-License-Identifier: GPL-3.0-or-later

#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "capabilities.h"
#include "klappeconfig.h"
#include "recorder.h"

using namespace Qt::StringLiterals;

// Speaks the same protocol as gpu-screen-recorder, without needing a GPU.
static constexpr auto FakeRecorder = R"(#!/usr/bin/env python3
import json, os, socket, sys
args = sys.argv[1:]
option = lambda name: args[args.index(name) + 1]
if option("-f") == "13":
    sys.exit("gsr error: no luck\ngsr error: consequence")
if option("-f") == "60" and option("-w") == "portal":
    sys.exit(60)
replay = "-r" in args
server = socket.socket(socket.AF_UNIX)
server.bind(option("-ipc"))
server.listen()
client = server.accept()[0].makefile("rw")
print("gsr info: update fps: 59, damage fps: 59", file=sys.stderr, flush=True)
for line in client:
    request = json.loads(line)
    reply = {"id": request["id"], "result": "ok"}
    if request["name"] == "save-replay":
        reply["data"] = "/replay_%s.mp4" % request.get("data", {}).get("seconds", "all")
    elif request["name"] == "stop-replay-recording":
        reply["data"] = "/side.mp4"
    elif request["name"] == "stop" and not replay:
        open(option("-o"), "w").write("video")
    client.write(json.dumps(reply) + "\n")
    client.flush()
    if request["name"] == "stop":
        break
)";

class RecorderTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    Capabilities m_capabilities;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QFile script(m_dir.filePath(u"gpu-screen-recorder"_s));
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write(FakeRecorder);
        script.close();
        script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("PATH", QByteArray(m_dir.path().toUtf8() + ':' + qgetenv("PATH")));
    }
    void init()
    {
        KlappeConfig::self()->setDefaults();
        KlappeConfig::setFolder(m_dir.filePath(u"out put"_s));
    }

    void recordPauseStop()
    {
        Recorder recorder(&m_capabilities);
        QSignalSpy saved(&recorder, &Recorder::fileSaved);
        recorder.start();
        QCOMPARE(recorder.state(), Recorder::Starting);
        QTRY_COMPARE(recorder.state(), Recorder::Running);
        QTRY_COMPARE(recorder.fps(), 59);
        recorder.togglePause();
        QTRY_COMPARE(recorder.state(), Recorder::Paused);
        recorder.togglePause();
        QTRY_COMPARE(recorder.state(), Recorder::Running);
        recorder.stop();
        QTRY_COMPARE(recorder.state(), Recorder::Idle);
        QCOMPARE(saved.count(), 1);
        QVERIFY(QFile::exists(recorder.lastFile()));
        QVERIFY2(recorder.error().isEmpty(), qPrintable(recorder.error()));
    }

    void replay()
    {
        KlappeConfig::setMode(u"replay"_s);
        Recorder recorder(&m_capabilities);
        recorder.start();
        QTRY_COMPARE(recorder.state(), Recorder::Running);
        recorder.saveReplay();
        QVERIFY(recorder.isSavingReplay());
        QTRY_COMPARE(recorder.lastFile(), u"/replay_all.mp4"_s);
        QVERIFY(!recorder.isSavingReplay());
        recorder.saveReplay(30);
        QTRY_COMPARE(recorder.lastFile(), u"/replay_30.mp4"_s);
        recorder.toggleSideRecording();
        QTRY_VERIFY(recorder.isSideRecording());
        recorder.toggleSideRecording();
        QTRY_COMPARE(recorder.lastFile(), u"/side.mp4"_s);
        recorder.stop();
        QTRY_COMPARE(recorder.state(), Recorder::Idle);
        QVERIFY2(recorder.error().isEmpty(), qPrintable(recorder.error()));
    }

    void reportsFirstError()
    {
        KlappeConfig::setFps(u"13"_s);
        Recorder recorder(&m_capabilities);
        recorder.start();
        QTRY_COMPARE(recorder.state(), Recorder::Idle);
        QVERIFY2(recorder.error().contains("no luck"_L1), qPrintable(recorder.error()));
    }

    void cancelingThePortalIsNoError()
    {
        KlappeConfig::setSource(u"portal"_s);
        Recorder recorder(&m_capabilities);
        recorder.start();
        QTRY_COMPARE(recorder.state(), Recorder::Idle);
        QVERIFY(recorder.error().isEmpty());
    }

    void finishesFileWhenDestroyed()
    {
        // Real recorders save on SIGINT; here it is enough that the process is gone.
        auto recorder = std::make_unique<Recorder>(&m_capabilities);
        recorder->start();
        QTRY_COMPARE(recorder->state(), Recorder::Running);
        recorder.reset();
    }
};

QTEST_GUILESS_MAIN(RecorderTest)
#include "recordertest.moc"
