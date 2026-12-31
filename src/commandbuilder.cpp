// SPDX-License-Identifier: GPL-3.0-or-later

#include "commandbuilder.h"

#include <KLocalizedString>
#include <KShell>

#include "klappeconfig.h"

using namespace Qt::StringLiterals;

namespace
{
QString yesNo(bool value)
{
    return value ? u"yes"_s : u"no"_s;
}

// “1920x1080@30hz|mjpeg” as listed by gpu-screen-recorder → capture source options.
QString cameraFormatOptions(const QString &format)
{
    const QString size = format.section(u'@', 0, 0);
    const QString rate = format.section(u'@', 1).section(u"hz"_s, 0, 0);
    const QString pixels = format.section(u'|', 1);
    if (size.isEmpty() || rate.isEmpty() || pixels.isEmpty())
        return {};
    return u";camera_width=%1;camera_height=%2;camera_fps=%3;pixfmt=%4"_s.arg(size.section(u'x', 0, 0), size.section(u'x', 1), rate, pixels);
}

QString captureSource(const KlappeConfig &config, const CommandContext &context, QString &error)
{
    if (const QString custom = config.customSource().trimmed(); !custom.isEmpty())
        return custom;

    QString source = config.source();
    if (source == "primary"_L1) {
        source = context.primaryScreen.isEmpty() ? u"screen"_s : context.primaryScreen;
    } else if (source == "region"_L1) {
        if (config.region().isEmpty())
            error = i18n("Select the region to capture first.");
        else
            source = config.region();
    } else if (source == "window"_L1) {
        if (config.windowId().trimmed().isEmpty())
            error = i18n("Enter the ID of the window to capture first.");
        else
            source = config.windowId().trimmed();
    } else if (source == "focused"_L1 && config.resolution().isEmpty()) {
        error = i18n("Capturing the focused window needs a fixed resolution. Choose one under “Show all options”.");
    }

    const QString camera = config.camera();
    const bool cameraIsSource = source.startsWith("/dev/"_L1);
    if (cameraIsSource) {
        if (source == camera)
            source += cameraFormatOptions(config.cameraFormat());
        if (config.cameraMirror())
            source += ";hflip=true"_L1;
    } else if (!camera.isEmpty()) {
        const QString position = config.cameraPosition();
        source += u"|%1;halign=%2;valign=%3;width=%4%;height=%4%"_s.arg(camera, position.section(u'-', 0, 0), position.section(u'-', 1), config.cameraSize());
        if (config.cameraMirror())
            source += ";hflip=true"_L1;
        source += cameraFormatOptions(config.cameraFormat());
    }
    return source;
}

QString streamTarget(const KlappeConfig &config, QString &error)
{
    const QString key = config.streamKey().trimmed();
    const QString service = config.streamService();
    if (service != "custom"_L1) {
        if (key.isEmpty())
            error = i18n("Enter your stream key first.");
        return (service == "youtube"_L1 ? u"rtmp://a.rtmp.youtube.com/live2/"_s : u"rtmp://live.twitch.tv/app/"_s) + key;
    }
    QString url = config.streamUrl().trimmed();
    if (url.isEmpty()) {
        error = i18n("Enter the server address to stream to first.");
        return url;
    }
    if (!key.isEmpty()) {
        if (!url.endsWith(u'/'))
            url += u'/';
        url += key;
    }
    return url;
}

QString streamContainer(const KlappeConfig &config, const QString &url)
{
    if (config.streamContainer() != "auto"_L1)
        return config.streamContainer();
    if (url.startsWith("http"_L1))
        return u"whip"_s;
    if (url.startsWith("srt:"_L1) || url.startsWith("udp:"_L1))
        return u"ts"_s;
    return u"flv"_s;
}
}

bool canLocateClicks(const KlappeConfig &config)
{
    const QString source = config.source();
    return config.customSource().trimmed().isEmpty() && !source.startsWith("/dev/"_L1) && source != "portal"_L1 && source != "window"_L1
        && source != "focused"_L1;
}

QString Command::preview(const QString &streamKey) const
{
    QStringList shown{u"gpu-screen-recorder"_s};
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        // Implementation details of this app, not something to copy into a terminal.
        if (arguments.at(i) == "-ipc"_L1 || (arguments.at(i) == "-p"_L1 && arguments.value(i + 1).endsWith("/klappe-overlay.so"_L1))) {
            ++i;
            continue;
        }
        shown << arguments.at(i);
    }
    QString text = KShell::joinArgs(shown);
    if (const QString key = streamKey.trimmed(); !key.isEmpty())
        text.replace(key, u"STREAM_KEY"_s);
    return text;
}

Command buildCommand(const KlappeConfig &config, const CommandContext &context)
{
    Command command;
    QStringList &args = command.arguments;
    const bool replay = config.mode() == "replay"_L1;
    const bool stream = config.mode() == "stream"_L1;

    // Report the first problem; later ones show up once it is fixed.
    const auto note = [&command](const QString &error) {
        if (command.error.isEmpty())
            command.error = error;
    };

    QString error;
    args << u"-w"_s << captureSource(config, context, error);
    note(error);

    if (!config.resolution().isEmpty())
        args << u"-s"_s << config.resolution();
    args << u"-f"_s << config.fps();
    args << u"-fm"_s << config.frameRateMode();
    args << u"-cursor"_s << yesNo(config.cursor());

    QString target;
    QString container = config.container();
    if (stream) {
        error.clear();
        target = streamTarget(config, error);
        note(error);
        container = streamContainer(config, target);
    }

    // Video
    QString codec = config.codec();
    if (config.encoder() == "cpu"_L1) {
        codec = u"h264"_s; // The only codec gpu-screen-recorder can encode on the CPU.
        args << u"-encoder"_s << u"cpu"_s;
    } else if (config.cpuFallback()) {
        args << u"-fallback-cpu-encoding"_s << u"yes"_s;
    }
    if (container == "webm"_L1) {
        if (codec == "auto"_L1) {
            for (const auto &candidate : {u"av1"_s, u"vp9"_s, u"vp8"_s}) {
                if (context.codecs.contains(candidate)) {
                    codec = candidate;
                    break;
                }
            }
        }
        if (!codec.startsWith("av1"_L1) && !codec.startsWith("vp"_L1))
            note(i18n("WebM files need the AV1, VP8 or VP9 codec. Choose one of those or another file format."));
    }
    if (codec != "auto"_L1)
        args << u"-k"_s << codec;

    if (stream) {
        args << u"-bm"_s << u"cbr"_s << u"-q"_s << config.streamBitrate();
    } else {
        if (config.bitrateMode() != "auto"_L1)
            args << u"-bm"_s << config.bitrateMode();
        args << u"-q"_s << (config.bitrateMode() == "cbr"_L1 ? config.bitrate() : config.quality());
    }
    if (config.colorRange() != "limited"_L1)
        args << u"-cr"_s << config.colorRange();
    if (config.pixelFormat() != "yuv420"_L1)
        args << u"-pixfmt"_s << config.pixelFormat();
    // These stay hidden on other graphics cards. The vendor is unknown until detection has finished.
    if ((context.gpuVendor == "nvidia"_L1 || context.gpuVendor.isEmpty()) && config.tune() != "performance"_L1)
        args << u"-tune"_s << config.tune();
    if ((context.gpuVendor == "amd"_L1 || context.gpuVendor.isEmpty()) && config.lowPower())
        args << u"-low-power"_s << u"yes"_s;
    if (config.keyframeInterval() != "2"_L1)
        args << u"-keyint"_s << config.keyframeInterval();

    // Audio
    QStringList audio;
    if (config.desktopAudio())
        audio << u"default_output"_s;
    if (config.microphone())
        audio << u"default_input"_s;
    audio += config.extraAudio();
    if (!audio.isEmpty()) {
        if (config.separateTracks()) {
            for (const QString &track : std::as_const(audio))
                args << u"-a"_s << track;
        } else {
            args << u"-a"_s << audio.join(u'|');
        }
        if (config.audioCodec() != "auto"_L1)
            args << u"-ac"_s << config.audioCodec();
        else if (container == "webm"_L1)
            args << u"-ac"_s << u"opus"_s; // gpu-screen-recorder would pick AAC, which WebM cannot hold.
        if (config.audioBitrate() != "0"_L1)
            args << u"-ab"_s << config.audioBitrate();
    }

    if (config.restorePortal())
        args << u"-restore-portal-session"_s << u"yes"_s;
    if (!config.portalTokenPath().isEmpty())
        args << u"-portal-session-token-filepath"_s << KShell::tildeExpand(config.portalTokenPath());

    // Files
    if (!config.script().isEmpty())
        args << u"-sc"_s << KShell::tildeExpand(config.script());
    if (config.excludeMetadata())
        args << u"-exclude-metadata"_s << u"yes"_s;
    if (config.firstFrameTimestamp() && !stream)
        args << u"-write-first-frame-ts"_s << u"yes"_s;

    // Advanced
    const QStringList plugins = config.plugins();
    for (const QString &plugin : plugins)
        args << u"-p"_s << plugin;
    // Last, to be on top of what other plugins draw.
    command.usesOverlay = !context.overlayPlugin.isEmpty() && (config.showKeys() != "off"_L1 || (config.showClicks() && canLocateClicks(config)));
    if (command.usesOverlay)
        args << u"-p"_s << context.overlayPlugin;
    if (!config.ffmpegOptions().isEmpty())
        args << u"-ffmpeg-opts"_s << config.ffmpegOptions();
    if (!config.ffmpegVideoOptions().isEmpty())
        args << u"-ffmpeg-video-opts"_s << config.ffmpegVideoOptions();
    if (!config.ffmpegAudioOptions().isEmpty())
        args << u"-ffmpeg-audio-opts"_s << config.ffmpegAudioOptions();
    if (config.glDebug())
        args << u"-gl-debug"_s << u"yes"_s;
    if (!config.extraArguments().trimmed().isEmpty()) {
        KShell::Errors shellError = KShell::NoError;
        const QStringList extra = KShell::splitArgs(config.extraArguments(), KShell::TildeExpand, &shellError);
        if (shellError != KShell::NoError)
            note(i18n("The extra arguments contain an unmatched quote."));
        args += extra;
    }

    // The recorder reports its frame rate once per second, which the UI shows.
    args << u"-v"_s << u"yes"_s;
    if (!context.socketPath.isEmpty())
        args << u"-ipc"_s << context.socketPath;

    // Output
    const QString folder = KShell::tildeExpand(config.folder());
    if (replay) {
        args << u"-c"_s << container << u"-r"_s << config.replaySeconds() << u"-replay-storage"_s << config.replayStorage();
        if (config.restartReplay())
            args << u"-restart-replay-on-save"_s << u"yes"_s;
        if (config.dateFolders())
            args << u"-df"_s << u"yes"_s;
        args << u"-ro"_s << folder << u"-o"_s << folder;
    } else if (stream) {
        command.authToken = config.authToken();
        args << u"-c"_s << container << u"-ro"_s << folder << u"-o"_s << target;
    } else {
        command.outputFile = u"%1/Video_%2.%3"_s.arg(folder, context.now.toString(u"yyyy-MM-dd_HH-mm-ss"_s), container);
        args << u"-o"_s << command.outputFile;
    }
    return command;
}
