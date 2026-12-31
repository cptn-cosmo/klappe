// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QJsonValue>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>

#include "commandbuilder.h"

class Capabilities;

/** Runs gpu-screen-recorder and controls it through its IPC socket. */
class Recorder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool active READ isActive NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    Q_PROPERTY(int elapsed READ elapsed NOTIFY elapsedChanged)
    Q_PROPERTY(int fps READ fps NOTIFY fpsChanged)
    Q_PROPERTY(bool sideRecording READ isSideRecording NOTIFY sideRecordingChanged)
    Q_PROPERTY(bool savingReplay READ isSavingReplay NOTIFY savingReplayChanged)
    Q_PROPERTY(QString lastFile READ lastFile NOTIFY lastFileChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString log READ log NOTIFY errorChanged)

public:
    enum State {
        Idle,
        Starting,
        Running,
        Paused,
        Stopping,
    };
    Q_ENUM(State)

    explicit Recorder(Capabilities *capabilities, QObject *parent = nullptr);
    ~Recorder() override;

    State state() const { return m_state; }
    bool isActive() const { return m_state != Idle; }
    /** The mode of the current run, which stays put when the setting changes. */
    QString mode() const { return m_mode; }
    int elapsed() const;
    int fps() const { return m_fps; }
    bool isSideRecording() const { return m_sideRecording; }
    bool isSavingReplay() const { return m_savingReplay; }
    QString lastFile() const { return m_lastFile; }
    QString error() const { return m_error; }
    QString log() const { return m_log; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void togglePause();
    /** Saves the last @p seconds, or the whole buffer when 0. */
    Q_INVOKABLE void saveReplay(int seconds = 0);
    /** Starts or stops a regular recording next to a running replay or stream. */
    Q_INVOKABLE void toggleSideRecording();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void dismissLastFile();

    Command command() const;

Q_SIGNALS:
    void stateChanged();
    void elapsedChanged();
    void fpsChanged();
    void sideRecordingChanged();
    void savingReplayChanged();
    void lastFileChanged();
    void errorChanged();

    void fileSaved(const QString &path);
    void failed(const QString &message);
    /** The recorder is about to start and will load the overlay plugin, which expects its data at @p path. */
    void overlayRequested(const QString &path);

private:
    enum class Request {
        Pause,
        Resume,
        SaveReplay,
        StartSideRecording,
        StopSideRecording,
        Stop,
    };

    void setState(State state);
    void setLastFile(const QString &path);
    void setSavingReplay(bool saving);
    void setSideRecording(bool recording);
    void fail(const QString &message);
    void markRunning();
    void send(Request request, const QString &name, const QJsonValue &data = {});
    void readReplies();
    void readLog();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    QString failureReason() const;

    Capabilities *const m_capabilities;
    QProcess m_process;
    QLocalSocket m_socket;
    QTimer m_connectTimer;
    QTimer m_clock;
    QElapsedTimer m_running;
    qint64 m_elapsedBefore = 0;

    State m_state = Idle;
    QString m_mode;
    QString m_socketPath;
    QString m_outputFile;
    QString m_lastFile;
    QString m_error;
    QString m_log;
    QByteArray m_logRest;
    QHash<int, Request> m_requests;
    int m_nextId = 1;
    int m_fps = 0;
    bool m_sideRecording = false;
    bool m_savingReplay = false;
};
