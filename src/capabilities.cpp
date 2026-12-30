// SPDX-License-Identifier: GPL-3.0-or-later

#include "capabilities.h"

#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>

#include <KLocalizedString>

using namespace Qt::StringLiterals;

namespace
{
QVariantMap entry(const QString &text, const QString &value)
{
    return {{u"text"_s, text}, {u"value"_s, value}};
}

QString codecLabel(QString codec)
{
    const bool vulkan = codec.endsWith("_vulkan"_L1);
    if (vulkan)
        codec.chop(7);
    const QString family = codec.section(u'_', 0, 0);
    const QString variant = codec.section(u'_', 1);

    QString label = family == "h264"_L1 ? u"H.264"_s : family == "hevc"_L1 ? u"HEVC (H.265)"_s : family.toUpper();
    if (variant == "hdr"_L1)
        label += u" HDR"_s;
    else if (variant == "10bit"_L1)
        label = i18n("%1 10-bit", label);
    return vulkan ? i18nc("@item video codec", "%1, Vulkan (experimental)", label) : label;
}
}

Capabilities::Capabilities(QObject *parent)
    : QObject(parent)
{
    if (qGuiApp) {
        connect(qGuiApp, &QGuiApplication::screenAdded, this, &Capabilities::refresh);
        connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Capabilities::refresh);
        connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, &Capabilities::changed);
    }
}

QString Capabilities::executable()
{
    return QStandardPaths::findExecutable(u"gpu-screen-recorder"_s);
}

QString Capabilities::primaryScreen()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    return screen ? screen->name() : QString();
}

void Capabilities::refresh()
{
    m_installed = !executable().isEmpty();
    if (!m_installed) {
        m_loaded = true;
        Q_EMIT changed();
        return;
    }
    query(u"--info"_s, &Capabilities::parseInfo);
    refreshAudio();
}

void Capabilities::refreshAudio()
{
    if (executable().isEmpty())
        return;
    query(u"--list-audio-devices"_s, &Capabilities::parseAudioDevices);
    query(u"--list-application-audio"_s, &Capabilities::parseAudioApplications);
}

void Capabilities::query(const QString &argument, void (Capabilities::*handler)(const QString &))
{
    auto *process = new QProcess(this);
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::finished, this, [this, process, handler] {
        (this->*handler)(QString::fromUtf8(process->readAllStandardOutput()));
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    process->start(executable(), {argument});
}

void Capabilities::parseInfo(const QString &output)
{
    m_codecs.clear();
    m_monitors.clear();
    m_cameras.clear();

    QString section;
    const QStringList lines = output.split(u'\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.startsWith("section="_L1)) {
            section = line.mid(8);
            continue;
        }
        const QString key = line.section(u'|', 0, 0);
        const QString value = line.section(u'|', 1);
        if (section == "system_info"_L1) {
            if (key == "display_server"_L1)
                m_wayland = value == "wayland"_L1;
            else if (key == "gsr_version"_L1)
                m_version = value;
        } else if (section == "gpu_info"_L1) {
            if (key == "vendor"_L1)
                m_gpuVendor = value;
        } else if (section == "video_codecs"_L1) {
            if (!key.endsWith("_software"_L1)) // Selected through the encoder setting instead.
                m_codecs << key;
        } else if (section == "capture_options"_L1) {
            if (key.startsWith("/dev/"_L1)) {
                if (m_cameras.isEmpty() || m_cameras.constLast().device != key)
                    m_cameras.append({key, {}});
                m_cameras.last().formats << value;
            } else if (!value.isEmpty()) {
                m_monitors.append({key, value});
            }
        }
    }
    m_loaded = true;
    Q_EMIT changed();
}

void Capabilities::parseAudioDevices(const QString &output)
{
    m_audioDevices.clear();
    const QStringList lines = output.split(u'\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QString name = line.section(u'|', 0, 0);
        if (name != "default_output"_L1 && name != "default_input"_L1) // These have their own switches.
            m_audioDevices << entry(line.section(u'|', 1), u"device:"_s + name);
    }
    Q_EMIT audioChanged();
}

void Capabilities::parseAudioApplications(const QString &output)
{
    m_audioApplications = output.split(u'\n', Qt::SkipEmptyParts);
    Q_EMIT audioChanged();
}

QVariantList Capabilities::codecs() const
{
    QVariantList list{entry(i18nc("@item video codec", "Automatic"), u"auto"_s)};
    for (const QString &codec : m_codecs)
        list << entry(codecLabel(codec), codec);
    return list;
}

QVariantList Capabilities::sources() const
{
    const QString primary = primaryScreen();
    QVariantList list{entry(primary.isEmpty() ? i18n("Primary screen") : i18n("Primary screen (%1)", primary), u"primary"_s)};
    for (const Monitor &monitor : m_monitors) {
        QString size = monitor.size;
        list << entry(i18nc("@item %1 is a connector like DP-1, %2 a resolution", "Screen %1, %2", monitor.name, size.replace(u'x', u'×')), monitor.name);
    }
    if (m_wayland) {
        list << entry(i18n("Window or screen, ask when starting"), u"portal"_s);
    } else {
        list << entry(i18n("Focused window"), u"focused"_s);
        list << entry(i18n("Specific window"), u"window"_s);
    }
    list << entry(i18n("Region"), u"region"_s);
    for (const Camera &camera : m_cameras)
        list << entry(i18n("Camera: %1", cameraName(camera.device)), camera.device);
    return list;
}

QVariantList Capabilities::cameras() const
{
    QVariantList list{entry(i18nc("@item no camera", "None"), QString())};
    for (const Camera &camera : m_cameras)
        list << entry(cameraName(camera.device), camera.device);
    return list;
}

QVariantList Capabilities::cameraFormats(const QString &device) const
{
    QVariantList list{entry(i18nc("@item camera format", "Automatic"), QString())};
    for (const Camera &camera : m_cameras) {
        if (camera.device != device)
            continue;
        for (const QString &format : camera.formats) {
            QString size = format.section(u'@', 0, 0);
            list << entry(i18nc("@item camera format: size, frame rate, pixel format", "%1, %2 fps, %3",
                                size.replace(u'x', u'×'),
                                format.section(u'@', 1).section(u"hz"_s, 0, 0),
                                format.section(u'|', 1).toUpper()),
                          format);
        }
    }
    return list;
}

QString Capabilities::cameraName(const QString &device) const
{
    const QString node = QFileInfo(device).fileName();
    QFile file(u"/sys/class/video4linux/%1/name"_s.arg(node));
    if (file.open(QIODevice::ReadOnly)) {
        if (const QString name = QString::fromUtf8(file.readAll()).trimmed(); !name.isEmpty())
            return u"%1 (%2)"_s.arg(name, node);
    }
    return device;
}
