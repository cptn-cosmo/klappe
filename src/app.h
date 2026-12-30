// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QTimer>

class KStatusNotifierItem;
class QAction;
class QWindow;
class Capabilities;
class Recorder;

/** Desktop integration: tray icon, global shortcuts, notifications and settings upkeep. */
class App : public QObject
{
    Q_OBJECT
    /** How many settings that are hidden by default differ from their default. */
    Q_PROPERTY(int customizedCount READ customizedCount NOTIFY configChanged)
    Q_PROPERTY(QString commandPreview READ commandPreview NOTIFY configChanged)

public:
    App(Capabilities *capabilities, Recorder *recorder, QObject *parent = nullptr);

    int customizedCount() const;
    QString commandPreview() const;

    void setWindow(QWindow *window);

    Q_INVOKABLE void resetAdvanced();
    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE void showInFolder(const QString &path);
    Q_INVOKABLE void copy(const QString &text);
    Q_INVOKABLE void configureShortcuts();
    /** Quits, after finishing a running recording. */
    Q_INVOKABLE void quit();

Q_SIGNALS:
    void configChanged();

private:
    void setupActions();
    void updateTray();
    void updateActions();
    void notifySaved(const QString &path);
    void notifyFailed(const QString &message);

    Recorder *const m_recorder;
    QTimer m_saveTimer;
    KStatusNotifierItem *m_tray = nullptr;
    QWindow *m_window = nullptr;
    QAction *m_toggleAction = nullptr;
    QAction *m_pauseAction = nullptr;
    QAction *m_saveReplayAction = nullptr;
    bool m_quitting = false;
};
