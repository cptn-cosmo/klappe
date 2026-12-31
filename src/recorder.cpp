// SPDX-License-Identifier: GPL-3.0-or-later

#include "recorder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

#include <KLocalizedString>
#include <KShell>

#include <csignal>
#include <sys/prctl.h>

#include "capabilities.h"
#include "inputwatcher.h"
#include "klappeconfig.h"
#include "overlaydata.h"

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace
{
// gpu-screen-recorder exits with this when the user dismisses the portal dialog.
constexpr int ExitCanceledByUser = 60;
constexpr qsizetype MaxLogSize = 64 * 1024;

QString overlayPlugin()
{
    if (!InputWatcher::isPermitted())
        return {};
    // Next to the program when run from the build folder.
    for (const QString &path : {QString(QCoreApplication::applicationDirPath() + "/klappe-overlay.so"_L1), QStringLiteral(KLAPPE_OVERLAY_PLUGIN)}) {
        if (QFile::exists(path))
            return path;
    }
    return {};
}
}

Recorder::Recorder(Capabilities *capabilities, QObject *parent)
    : QObject(parent)
    , m_capabilities(capabilities)
{
    m_process.setStandardOutputFile(QProcess::nullDevice());
    // Should this app die, the recorder still finishes the file and exits.
    m_process.setChildProcessModifier([] {
        prctl(PR_SET_PDEATHSIG, SIGINT);
    });
    connect(&m_process, &QProcess::readyReadStandardError, this, &Recorder::readLog);
    connect(&m_process, &QProcess::finished, this, &Recorder::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setState(Idle);
            fail(i18n("GPU Screen Recorder could not be started: %1", m_process.errorString()));
        }
    });

    m_connectTimer.setInterval(100ms);
    connect(&m_connectTimer, &QTimer::timeout, this, [this] {
        if (m_socket.state() == QLocalSocket::UnconnectedState && QFile::exists(m_socketPath))
            m_socket.connectToServer(m_socketPath);
    });
    connect(&m_socket, &QLocalSocket::connected, this, [this] {
        m_connectTimer.stop();
        // With the portal, nothing is captured until the user has picked something,
        // so there the first frame rate report counts as the start.
        if (m_state == Starting && KlappeConfig::source() != "portal"_L1)
            markRunning();
    });
    connect(&m_socket, &QLocalSocket::readyRead, this, &Recorder::readReplies);

    m_clock.setInterval(1s);
    connect(&m_clock, &QTimer::timeout, this, &Recorder::elapsedChanged);
}

Recorder::~Recorder()
{
    // Reached when the session ends while recording. QProcess would kill the
    // recorder, so give it time to finish the file.
    if (m_process.state() != QProcess::NotRunning) {
        m_process.disconnect(this);
        m_socket.disconnect(this);
        ::kill(pid_t(m_process.processId()), SIGINT);
        m_process.waitForFinished(30000);
    }
}

int Recorder::elapsed() const
{
    return int((m_elapsedBefore + (m_state == Running ? m_running.elapsed() : 0)) / 1000);
}

Command Recorder::command() const
{
    return buildCommand(*KlappeConfig::self(),
                        {
                            .primaryScreen = Capabilities::primaryScreen(),
                            .codecs = m_capabilities->codecNames(),
                            .gpuVendor = m_capabilities->gpuVendor(),
                            .socketPath = m_socketPath,
                            .now = QDateTime::currentDateTime(),
                            .overlayPlugin = overlayPlugin(),
                        });
}

void Recorder::start()
{
    if (isActive())
        return;
    dismissError();
    dismissLastFile();
    m_log.clear();
    m_logRest.clear();

    const QString program = Capabilities::executable();
    if (program.isEmpty()) {
        fail(i18n("GPU Screen Recorder is not installed."));
        return;
    }

    m_socketPath = u"%1/klappe-%2.sock"_s.arg(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).arg(QCoreApplication::applicationPid());
    const Command command = this->command();
    if (!command.error.isEmpty()) {
        fail(command.error);
        return;
    }
    const QString folder = KShell::tildeExpand(KlappeConfig::folder());
    if (!QDir().mkpath(folder)) {
        fail(i18n("The folder “%1” cannot be created.", folder));
        return;
    }

    QFile::remove(m_socketPath);
    m_outputFile = command.outputFile;
    m_mode = KlappeConfig::mode();
    m_elapsedBefore = 0;
    m_fps = 0;
    m_requests.clear();
    Q_EMIT fpsChanged();
    Q_EMIT elapsedChanged();

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    if (!command.authToken.isEmpty())
        environment.insert(u"GSR_AUTH"_s, command.authToken);
    if (command.usesOverlay) {
        const QString path = u"%1/klappe-%2.overlay"_s.arg(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).arg(QCoreApplication::applicationPid());
        environment.insert(QString::fromLatin1(Overlay::EnvironmentVariable), path);
        Q_EMIT overlayRequested(path);
    }
    m_process.setProcessEnvironment(environment);

    setState(Starting);
    m_process.start(program, command.arguments);
    m_connectTimer.start();
}

void Recorder::stop()
{
    if (!isActive() || m_state == Stopping)
        return;
    if (m_state == Running)
        m_elapsedBefore += m_running.elapsed();
    m_clock.stop();
    setState(Stopping);
    if (m_socket.state() == QLocalSocket::ConnectedState)
        send(Request::Stop, u"stop"_s);
    else if (m_process.processId() > 0)
        ::kill(pid_t(m_process.processId()), SIGINT);
}

void Recorder::toggle()
{
    if (isActive())
        stop();
    else
        start();
}

void Recorder::togglePause()
{
    if (m_mode != "record"_L1)
        return;
    if (m_state == Running)
        send(Request::Pause, u"set-paused"_s, true);
    else if (m_state == Paused)
        send(Request::Resume, u"set-paused"_s, false);
}

void Recorder::saveReplay(int seconds)
{
    if (m_mode != "replay"_L1 || m_state != Running || m_savingReplay)
        return;
    setSavingReplay(true);
    send(Request::SaveReplay, u"save-replay"_s, seconds > 0 ? QJsonValue(QJsonObject{{u"seconds"_s, seconds}}) : QJsonValue());
}

void Recorder::toggleSideRecording()
{
    if (m_mode == "record"_L1 || m_state != Running)
        return;
    if (m_sideRecording)
        send(Request::StopSideRecording, u"stop-replay-recording"_s);
    else
        send(Request::StartSideRecording, u"start-replay-recording"_s);
}

void Recorder::dismissError()
{
    if (m_error.isEmpty())
        return;
    m_error.clear();
    Q_EMIT errorChanged();
}

void Recorder::dismissLastFile()
{
    if (m_lastFile.isEmpty())
        return;
    m_lastFile.clear();
    Q_EMIT lastFileChanged();
}

void Recorder::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    Q_EMIT stateChanged();
}

void Recorder::setLastFile(const QString &path)
{
    m_lastFile = path;
    Q_EMIT lastFileChanged();
    Q_EMIT fileSaved(path);
}

void Recorder::setSavingReplay(bool saving)
{
    if (m_savingReplay == saving)
        return;
    m_savingReplay = saving;
    Q_EMIT savingReplayChanged();
}

void Recorder::setSideRecording(bool recording)
{
    if (m_sideRecording == recording)
        return;
    m_sideRecording = recording;
    Q_EMIT sideRecordingChanged();
}

void Recorder::fail(const QString &message)
{
    m_error = message;
    Q_EMIT errorChanged();
    Q_EMIT failed(message);
}

void Recorder::markRunning()
{
    m_running.start();
    m_clock.start();
    setState(Running);
}

void Recorder::send(Request request, const QString &name, const QJsonValue &data)
{
    const int id = m_nextId++;
    m_requests.insert(id, request);
    QJsonObject object{{u"id"_s, id}, {u"name"_s, name}};
    if (!data.isNull())
        object.insert(u"data"_s, data);
    m_socket.write(QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n');
    m_socket.flush();
}

void Recorder::readReplies()
{
    while (m_socket.canReadLine()) {
        const QJsonObject reply = QJsonDocument::fromJson(m_socket.readLine()).object();
        const auto it = m_requests.constFind(reply.value("id"_L1).toInt());
        if (it == m_requests.constEnd())
            continue;
        const Request request = it.value();
        m_requests.erase(it);

        const bool ok = reply.value("result"_L1).toString() == "ok"_L1;
        const QString data = reply.value("data"_L1).toString();
        if (request == Request::SaveReplay)
            setSavingReplay(false);
        if (!ok) {
            fail(i18n("GPU Screen Recorder reported a problem: %1", data));
            continue;
        }

        switch (request) {
        case Request::Pause:
            if (m_state == Running) {
                m_elapsedBefore += m_running.elapsed();
                m_clock.stop();
                setState(Paused);
            }
            break;
        case Request::Resume:
            if (m_state == Paused)
                markRunning();
            break;
        case Request::StartSideRecording:
            setSideRecording(true);
            break;
        case Request::StopSideRecording:
            setSideRecording(false);
            [[fallthrough]];
        case Request::SaveReplay:
            if (!data.isEmpty())
                setLastFile(data);
            break;
        case Request::Stop:
            break; // Reported once the process has exited.
        }
    }
}

void Recorder::readLog()
{
    static const QRegularExpression fpsReport(u"update fps: (\\d+)"_s);

    m_logRest += m_process.readAllStandardError();
    qsizetype end;
    while ((end = m_logRest.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(m_logRest.first(end));
        m_logRest.remove(0, end + 1);
        if (const auto match = fpsReport.match(line); match.hasMatch()) {
            m_fps = match.capturedView(1).toInt();
            Q_EMIT fpsChanged();
            if (m_state == Starting)
                markRunning();
            continue;
        }
        m_log += line + u'\n';
    }
    if (m_log.size() > MaxLogSize)
        m_log = m_log.last(MaxLogSize / 2);
}

void Recorder::onFinished(int exitCode, QProcess::ExitStatus status)
{
    readLog();
    readReplies();
    m_connectTimer.stop();
    m_clock.stop();
    m_socket.abort();
    QFile::remove(m_socketPath);

    const bool stopRequested = m_state == Stopping;
    const bool hasFile = !m_outputFile.isEmpty() && QFileInfo(m_outputFile).size() > 0;
    setSavingReplay(false);
    setSideRecording(false);
    setState(Idle);

    if (status == QProcess::NormalExit && exitCode == ExitCanceledByUser)
        return;
    const bool success = status == QProcess::NormalExit && exitCode == 0;
    if (success && hasFile)
        setLastFile(m_outputFile);
    else if (!success)
        fail(failureReason());
    else if (!stopRequested)
        fail(i18n("GPU Screen Recorder stopped unexpectedly."));
}

QString Recorder::failureReason() const
{
    // The first error is the cause, the ones after it are consequences.
    static const QRegularExpression errorLine(u"^gsr error: (?:Error: )?(.+?)(?:, expected one of:)?$"_s, QRegularExpression::MultilineOption);
    if (const auto match = errorLine.match(m_log); match.hasMatch())
        return i18n("Recording failed: %1", match.captured(1).trimmed());
    if (m_process.exitStatus() == QProcess::CrashExit)
        return i18n("GPU Screen Recorder crashed.");
    return i18n("GPU Screen Recorder failed with exit code %1.", m_process.exitCode());
}
