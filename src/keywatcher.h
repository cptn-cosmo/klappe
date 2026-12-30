// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>

#include "keydecoder.h"

/**
 * Reports key presses from every keyboard, whichever window has the focus.
 *
 * Wayland keeps these from applications, so they are read from the kernel. That needs
 * access to /dev/input. Devices are only open while the watcher is running.
 */
class KeyWatcher : public QObject
{
    Q_OBJECT

public:
    explicit KeyWatcher(QObject *parent = nullptr);
    ~KeyWatcher() override;

    static bool isPermitted();

    void start();
    void stop();

    KeyDecoder &decoder() { return m_decoder; }

Q_SIGNALS:
    void pressed(const KeyPress &press);

private:
    void scan();
    void open(const QString &path);
    void close(const QString &path);
    void read(const QString &path, int fd);

    struct Device {
        int fd;
        class QSocketNotifier *notifier;
    };

    KeyDecoder m_decoder;
    QFileSystemWatcher m_directory;
    QTimer m_scanTimer;
    QHash<QString, Device> m_devices;
    bool m_running = false;
};
