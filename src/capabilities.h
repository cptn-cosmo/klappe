// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

/**
 * What gpu-screen-recorder can do on this machine.
 *
 * Lists meant for combo boxes hold { text, value } maps.
 */
class Capabilities : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded READ isLoaded NOTIFY changed)
    Q_PROPERTY(bool installed READ isInstalled NOTIFY changed)
    Q_PROPERTY(bool wayland READ isWayland NOTIFY changed)
    Q_PROPERTY(QString gpuVendor READ gpuVendor NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(QVariantList codecs READ codecs NOTIFY changed)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    Q_PROPERTY(QVariantList cameras READ cameras NOTIFY changed)
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioChanged)
    Q_PROPERTY(QStringList audioApplications READ audioApplications NOTIFY audioChanged)

public:
    explicit Capabilities(QObject *parent = nullptr);

    static QString executable();
    static QString primaryScreen();

    bool isLoaded() const { return m_loaded; }
    bool isInstalled() const { return m_installed; }
    bool isWayland() const { return m_wayland; }
    QString gpuVendor() const { return m_gpuVendor; }
    QString version() const { return m_version; }
    QStringList codecNames() const { return m_codecs; }
    QVariantList codecs() const;
    QVariantList sources() const;
    QVariantList cameras() const;
    QVariantList audioDevices() const { return m_audioDevices; }
    QStringList audioApplications() const { return m_audioApplications; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshAudio();
    /** The formats the given camera supports, for a combo box. */
    Q_INVOKABLE QVariantList cameraFormats(const QString &device) const;

    void parseInfo(const QString &output);
    void parseAudioDevices(const QString &output);

Q_SIGNALS:
    void changed();
    void audioChanged();

private:
    struct Monitor {
        QString name;
        QString size;
    };
    struct Camera {
        QString device;
        QStringList formats;
    };

    void query(const QString &argument, void (Capabilities::*handler)(const QString &));
    void parseAudioApplications(const QString &output);
    QString cameraName(const QString &device) const;

    bool m_loaded = false;
    bool m_installed = true;
    bool m_wayland = true;
    QString m_gpuVendor;
    QString m_version;
    QStringList m_codecs;
    QList<Monitor> m_monitors;
    QList<Camera> m_cameras;
    QVariantList m_audioDevices;
    QStringList m_audioApplications;
};
