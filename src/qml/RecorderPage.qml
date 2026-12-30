// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

FormCard.FormCardPage {
    id: page

    readonly property bool all: Config.showAll
    readonly property bool replay: Config.mode === "replay"
    readonly property bool stream: Config.mode === "stream"
    readonly property bool cameraIsSource: Config.source.startsWith("/dev/")
    // Changes only apply to the next run, so nothing can be edited during one.
    readonly property bool editable: !Recorder.active

    function audioText(source: string): string {
        const name = source.slice(source.indexOf(":") + 1);
        if (source.startsWith("app-inverse:"))
            return i18n("All applications except %1", name);
        const device = Capabilities.audioDevices.find(entry => entry.value === source);
        return device ? device.text : name;
    }
    function without(list: var, index: int): var {
        return list.filter((entry, position) => position !== index);
    }

    title: i18n("Klappe")

    actions: [
        Kirigami.Action {
            displayComponent: QQC2.Switch {
                text: i18nc("@option:check", "Show all options")
                checked: Config.showAll
                onToggled: Config.showAll = checked
            }
        },
        Kirigami.Action {
            text: i18n("Refresh Devices")
            icon.name: "view-refresh"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: Capabilities.refresh()
        },
        Kirigami.Action {
            text: i18n("Configure Global Shortcuts…")
            icon.name: "configure-shortcuts"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: App.configureShortcuts()
        },
        Kirigami.Action {
            text: i18n("About Klappe")
            icon.name: "help-about"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: applicationWindow().pageStack.layers.push(aboutPage)
        }
    ]

    header: ColumnLayout {
        spacing: 0

        Kirigami.NavigationTabBar {
            Layout.fillWidth: true
            enabled: page.editable
            actions: [
                Kirigami.Action {
                    text: i18nc("@title:tab", "Record")
                    icon.name: "media-record"
                    checked: Config.mode === "record"
                    onTriggered: Config.mode = "record"
                },
                Kirigami.Action {
                    text: i18nc("@title:tab", "Replay")
                    icon.name: "media-seek-backward"
                    checked: page.replay
                    onTriggered: Config.mode = "replay"
                },
                Kirigami.Action {
                    text: i18nc("@title:tab", "Stream")
                    icon.name: "network-wireless"
                    checked: page.stream
                    onTriggered: Config.mode = "stream"
                }
            ]
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Header
            type: Kirigami.MessageType.Error
            visible: !Capabilities.installed
            text: i18n("GPU Screen Recorder is not installed. Install the gpu-screen-recorder package, then refresh.")
            actions: Kirigami.Action {
                text: i18n("Refresh")
                icon.name: "view-refresh"
                onTriggered: Capabilities.refresh()
            }
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Header
            type: Kirigami.MessageType.Error
            visible: Recorder.error.length > 0
            text: Recorder.error
            actions: [
                Kirigami.Action {
                    text: i18n("Show Log")
                    icon.name: "text-x-log"
                    visible: Recorder.log.length > 0
                    onTriggered: logDialog.open()
                },
                Kirigami.Action {
                    text: i18n("Dismiss")
                    icon.name: "dialog-close"
                    onTriggered: Recorder.dismissError()
                }
            ]
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Header
            type: Kirigami.MessageType.Positive
            visible: Recorder.lastFile.length > 0
            text: i18n("Saved %1", Recorder.lastFile.split("/").pop())
            actions: [
                Kirigami.Action {
                    text: i18n("Open")
                    icon.name: "media-playback-start"
                    onTriggered: App.openFile(Recorder.lastFile)
                },
                Kirigami.Action {
                    text: i18n("Show in Folder")
                    icon.name: "folder-open"
                    onTriggered: App.showInFolder(Recorder.lastFile)
                },
                Kirigami.Action {
                    text: i18n("Dismiss")
                    icon.name: "dialog-close"
                    onTriggered: Recorder.dismissLastFile()
                }
            ]
        }
    }

    footer: RecordBar {}

    // ── Replay ──────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: page.replay
        title: i18nc("@title:group", "Replay")
    }
    FormCard.FormCard {
        visible: page.replay
        enabled: page.editable

        ConfigPreset {
            key: "replaySeconds"
            text: i18n("Keep the last")
            description: i18n("Runs in the background. Nothing is written until you save a replay.")
            customLabel: i18n("Seconds (2 to 86400)")
            validator: IntValidator { bottom: 2; top: 86400 }
            options: [
                { text: i18n("30 seconds"), value: "30" },
                { text: i18n("1 minute"), value: "60" },
                { text: i18n("2 minutes"), value: "120" },
                { text: i18n("5 minutes"), value: "300" },
                { text: i18n("10 minutes"), value: "600" },
                { text: i18n("30 minutes"), value: "1800" }
            ]
        }
        ConfigCombo {
            visible: page.all
            key: "replayStorage"
            text: i18n("Keep the buffer in")
            description: Config.replayStorage === "disk" ? i18n("Writes constantly, which wears out SSDs.") : ""
            options: [
                { text: i18n("Memory"), value: "ram" },
                { text: i18n("Disk"), value: "disk" }
            ]
        }
        ConfigSwitch {
            visible: page.all
            key: "restartReplay"
            text: i18n("Start over after saving")
            description: i18n("Two saved replays never overlap.")
        }
        ConfigSwitch {
            visible: page.all
            key: "dateFolders"
            text: i18n("Sort replays into folders by date")
        }
    }

    // ── Stream ──────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: page.stream
        title: i18nc("@title:group", "Stream")
    }
    FormCard.FormCard {
        visible: page.stream
        enabled: page.editable

        ConfigCombo {
            key: "streamService"
            text: i18n("Service")
            options: [
                { text: "Twitch", value: "twitch" },
                { text: "YouTube", value: "youtube" },
                { text: i18n("Custom server"), value: "custom" }
            ]
        }
        ConfigText {
            visible: Config.streamService === "custom"
            key: "streamUrl"
            label: i18n("Server address")
            placeholderText: "rtmp://example.com/live"
        }
        FormCard.FormPasswordFieldDelegate {
            label: Config.streamService === "custom" ? i18n("Stream key (optional)") : i18n("Stream key")
            text: Config.streamKey
            onTextChanged: {
                if (text !== Config.streamKey)
                    Config.streamKey = text;
            }
        }
        ConfigPreset {
            key: "streamBitrate"
            text: i18n("Bitrate")
            customLabel: i18n("Bitrate in kbps")
            validator: IntValidator { bottom: 100; top: 500000 }
            options: [
                { text: i18n("3 Mbps, for 720p"), value: "3000" },
                { text: i18n("6 Mbps, for 1080p"), value: "6000" },
                { text: i18n("8 Mbps"), value: "8000" },
                { text: i18n("12 Mbps, for 1440p"), value: "12000" },
                { text: i18n("20 Mbps"), value: "20000" }
            ]
        }
        ConfigCombo {
            visible: page.all
            key: "streamContainer"
            text: i18n("Stream format")
            options: [
                { text: i18n("Automatic"), value: "auto" },
                { text: "FLV (RTMP)", value: "flv" },
                { text: "WHIP (WebRTC)", value: "whip" },
                { text: "HLS", value: "m3u8" },
                { text: "MPEG-TS (SRT, UDP)", value: "ts" }
            ]
        }
        FormCard.FormPasswordFieldDelegate {
            visible: page.all
            label: i18n("Access token, for WHIP servers that require one")
            placeholderText: i18n("Token or user:password")
            text: Config.authToken
            onTextChanged: {
                if (text !== Config.authToken)
                    Config.authToken = text;
            }
        }
    }

    // ── Capture ─────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        title: i18nc("@title:group", "Video")
    }
    FormCard.FormCard {
        enabled: page.editable

        ConfigCombo {
            key: "source"
            text: i18n("Capture")
            options: Capabilities.sources
            enabled: Config.customSource.length === 0
        }
        FormCard.FormButtonDelegate {
            visible: Config.source === "region"
            text: Config.region.length > 0 ? i18n("Change Region…") : i18n("Select Region…")
            description: Config.region.replace("x", " × ").replace("+", i18nc("between the size and the position of a region", " at ")).replace("+", ", ")
            icon.name: "select-rectangular"
            onClicked: regionPicker.active = true
        }
        ConfigText {
            visible: Config.source === "window"
            key: "windowId"
            label: i18n("Window ID")
            description: i18n("Printed by “xdotool selectwindow”.")
        }
        ConfigCombo {
            visible: !page.stream && Config.bitrateMode !== "cbr"
            key: "quality"
            text: i18n("Quality")
            options: [
                { text: i18nc("@item video quality", "Medium"), value: "medium" },
                { text: i18nc("@item video quality", "High"), value: "high" },
                { text: i18nc("@item video quality", "Very high"), value: "very_high" },
                { text: i18nc("@item video quality", "Ultra"), value: "ultra" }
            ]
        }
        ConfigPreset {
            visible: !page.stream && Config.bitrateMode === "cbr"
            key: "bitrate"
            text: i18n("Bitrate")
            customLabel: i18n("Bitrate in kbps")
            validator: IntValidator { bottom: 100; top: 500000 }
            options: [
                { text: i18n("10 Mbps"), value: "10000" },
                { text: i18n("20 Mbps"), value: "20000" },
                { text: i18n("40 Mbps"), value: "40000" },
                { text: i18n("80 Mbps"), value: "80000" }
            ]
        }
        ConfigPreset {
            key: "fps"
            text: i18n("Frame rate")
            customLabel: i18n("Frames per second")
            validator: IntValidator { bottom: 1; top: 1000 }
            options: ["30", "60", "120", "144"].map(rate => ({ text: i18n("%1 fps", rate), value: rate }))
        }
        ConfigPreset {
            visible: page.all
            key: "resolution"
            text: i18n("Resolution limit")
            description: i18n("Larger pictures are scaled down and keep their shape.")
            customLabel: i18n("Width and height")
            customPlaceholder: "1920x1080"
            validator: RegularExpressionValidator { regularExpression: /[1-9]\d{1,4}x[1-9]\d{1,4}/ }
            options: [
                { text: i18nc("@item resolution", "Original size"), value: "" },
                { text: "3840 × 2160", value: "3840x2160" },
                { text: "2560 × 1440", value: "2560x1440" },
                { text: "1920 × 1080", value: "1920x1080" },
                { text: "1280 × 720", value: "1280x720" }
            ]
        }
        ConfigSwitch {
            visible: page.all
            key: "cursor"
            text: i18n("Record the mouse pointer")
        }
        ConfigSwitch {
            visible: page.all && Config.source === "portal"
            key: "restorePortal"
            text: i18n("Remember the chosen window or screen")
        }
        ConfigPath {
            visible: page.all && Config.source === "portal" && Config.restorePortal
            key: "portalTokenPath"
            text: i18n("File for the remembered choice")
            emptyText: i18n("Default location")
        }
        ConfigText {
            visible: page.all
            key: "customSource"
            label: i18n("Custom capture source")
            description: i18n("Replaces the choice above and the camera. Combine sources with “|”.")
            placeholderText: "DP-1|DP-2;x=1920"
        }
    }

    // ── Encoding ────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: page.all
        title: i18nc("@title:group", "Encoding")
    }
    FormCard.FormCard {
        visible: page.all
        enabled: page.editable

        ConfigCombo {
            key: "encoder"
            text: i18n("Encode on")
            description: Config.encoder === "cpu" ? i18n("Always uses H.264 and slows down games.") : ""
            options: [
                { text: i18n("Graphics card"), value: "gpu" },
                { text: i18n("Processor"), value: "cpu" }
            ]
        }
        ConfigSwitch {
            visible: Config.encoder === "gpu"
            key: "cpuFallback"
            text: i18n("Use the processor if the graphics card cannot encode")
        }
        ConfigCombo {
            visible: Config.encoder === "gpu"
            key: "codec"
            text: i18n("Video codec")
            description: i18n("H.264 plays everywhere. HEVC and AV1 make smaller files.")
            options: Capabilities.codecs
        }
        ConfigCombo {
            visible: !page.stream
            key: "bitrateMode"
            text: i18n("Bitrate mode")
            description: page.replay ? i18n("A constant bitrate keeps the memory use of replays predictable.") : ""
            options: [
                { text: i18n("Automatic"), value: "auto" },
                { text: i18n("Constant quality"), value: "qp" },
                { text: i18n("Variable bitrate"), value: "vbr" },
                { text: i18n("Constant bitrate"), value: "cbr" }
            ]
        }
        ConfigCombo {
            key: "frameRateMode"
            text: i18n("Frame rate mode")
            description: Config.frameRateMode === "cfr" ? i18n("Some video editors need this, but it can overload the encoder in heavy games.")
                : Config.frameRateMode === "content" ? i18n("Only works when capturing through “Window or screen, ask when starting” or on X11.") : ""
            options: [
                { text: i18n("Variable"), value: "vfr" },
                { text: i18n("Constant"), value: "cfr" },
                { text: i18n("Match the content"), value: "content" }
            ]
        }
        ConfigCombo {
            key: "keyframeInterval"
            text: i18n("Keyframe every")
            description: i18n("Shorter intervals make seeking more precise.")
            options: [
                { text: i18n("0.5 seconds"), value: "0.5" },
                { text: i18n("1 second"), value: "1" },
                { text: i18n("2 seconds"), value: "2" },
                { text: i18n("4 seconds"), value: "4" },
                { text: i18n("10 seconds"), value: "10" }
            ]
        }
        ConfigCombo {
            key: "colorRange"
            text: i18n("Color range")
            description: Config.colorRange === "full" ? i18n("Some players and websites show wrong colors.") : ""
            options: [
                { text: i18nc("@item color range", "Limited"), value: "limited" },
                { text: i18nc("@item color range", "Full"), value: "full" }
            ]
        }
        ConfigCombo {
            key: "pixelFormat"
            text: i18n("Color detail")
            description: Config.pixelFormat === "yuv444" ? i18n("Sharper colored text, but larger files that not every player opens.") : ""
            options: [
                { text: i18n("Normal (4:2:0)"), value: "yuv420" },
                { text: i18n("Full (4:4:4)"), value: "yuv444" }
            ]
        }
        ConfigCombo {
            visible: Capabilities.gpuVendor === "nvidia"
            key: "tune"
            text: i18n("Optimize for")
            options: [
                { text: i18n("Performance"), value: "performance" },
                { text: i18n("Quality"), value: "quality" }
            ]
        }
        ConfigSwitch {
            visible: Capabilities.gpuVendor === "amd"
            key: "lowPower"
            text: i18n("Low power mode")
            description: i18n("Lets AMD graphics cards clock down while recording. May reduce performance.")
        }
    }

    // ── Audio ───────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        title: i18nc("@title:group", "Audio")
    }
    FormCard.FormCard {
        enabled: page.editable

        ConfigSwitch {
            key: "desktopAudio"
            text: i18n("Desktop audio")
            icon.name: "audio-speakers-symbolic"
        }
        ConfigSwitch {
            key: "microphone"
            text: i18n("Microphone")
            icon.name: "audio-input-microphone-symbolic"
        }
        Repeater {
            model: page.all ? Config.extraAudio : []
            RemovableRow {
                required property string modelData
                required property int index
                text: page.audioText(modelData)
                description: modelData.startsWith("device:") ? i18n("Device") : i18n("Application")
                onRemoved: Config.extraAudio = page.without(Config.extraAudio, index)
            }
        }
        FormCard.FormButtonDelegate {
            visible: page.all
            text: i18n("Add Device or Application…")
            icon.name: "list-add"
            onClicked: audioDialog.open()
        }
        ConfigSwitch {
            visible: page.all
            key: "separateTracks"
            text: i18n("Separate track for each source")
            description: i18n("Useful for editing. Most players only play the first track.")
        }
        ConfigCombo {
            visible: page.all
            key: "audioCodec"
            text: i18n("Audio codec")
            options: [
                { text: i18n("Automatic"), value: "auto" },
                { text: "Opus", value: "opus" },
                { text: "AAC", value: "aac" },
                { text: "MP3", value: "mp3" }
            ]
        }
        ConfigCombo {
            visible: page.all
            key: "audioBitrate"
            text: i18n("Audio bitrate")
            options: [{ text: i18n("Automatic"), value: "0" }].concat(["96", "128", "160", "192", "256", "320"].map(rate => ({ text: i18n("%1 kbps", rate), value: rate })))
        }
    }

    // ── Camera ──────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: page.all && Capabilities.cameras.length > 1
        title: page.cameraIsSource ? i18nc("@title:group", "Camera") : i18nc("@title:group", "Camera Overlay")
    }
    FormCard.FormCard {
        visible: page.all && Capabilities.cameras.length > 1
        enabled: page.editable

        ConfigCombo {
            visible: !page.cameraIsSource
            key: "camera"
            text: i18n("Camera")
            options: Capabilities.cameras
        }
        ConfigCombo {
            visible: !page.cameraIsSource && Config.camera.length > 0
            key: "cameraPosition"
            text: i18n("Position")
            options: [
                { text: i18n("Top left"), value: "start-start" },
                { text: i18n("Top right"), value: "end-start" },
                { text: i18n("Bottom left"), value: "start-end" },
                { text: i18n("Bottom right"), value: "end-end" },
                { text: i18n("Center"), value: "center-center" }
            ]
        }
        ConfigPreset {
            visible: !page.cameraIsSource && Config.camera.length > 0
            key: "cameraSize"
            text: i18n("Size")
            customLabel: i18n("Percent of the video size")
            validator: IntValidator { bottom: 1; top: 100 }
            options: ["15", "20", "25", "33", "50"].map(size => ({ text: i18nc("@item camera size in percent", "%1%", size), value: size }))
        }
        ConfigCombo {
            visible: !page.cameraIsSource && Config.camera.length > 0
            key: "cameraFormat"
            text: i18n("Camera format")
            options: Capabilities.loaded ? Capabilities.cameraFormats(Config.camera) : []
        }
        ConfigSwitch {
            visible: page.cameraIsSource || Config.camera.length > 0
            key: "cameraMirror"
            text: i18n("Mirror the picture")
        }
    }

    // ── Files ───────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: !page.stream || page.all
        title: i18nc("@title:group", "Files")
    }
    FormCard.FormCard {
        visible: !page.stream || page.all
        enabled: page.editable

        ConfigPath {
            key: "folder"
            folder: true
            optional: false
            text: i18n("Save to")
        }
        ConfigCombo {
            visible: page.all && !page.stream
            key: "container"
            text: i18n("File format")
            options: [
                { text: "MP4", value: "mp4" },
                { text: "Matroska (MKV)", value: "mkv" },
                { text: "WebM", value: "webm" },
                { text: "QuickTime (MOV)", value: "mov" },
                { text: "FLV", value: "flv" },
                { text: "MPEG-TS", value: "ts" }
            ]
        }
        ConfigPath {
            visible: page.all
            key: "script"
            text: i18n("Run a script after saving")
        }
        ConfigSwitch {
            visible: page.all
            key: "excludeMetadata"
            text: i18n("Leave out personal metadata")
            description: i18n("Audio tracks are otherwise named after your devices.")
        }
        ConfigSwitch {
            visible: page.all && !page.stream
            key: "firstFrameTimestamp"
            text: i18n("Write the start time to a separate file")
            description: i18n("Helps to synchronize the video with other recordings.")
        }
    }

    // ── Advanced ────────────────────────────────────────────────────────────

    FormCard.FormHeader {
        visible: page.all
        title: i18nc("@title:group", "Advanced")
    }
    FormCard.FormCard {
        visible: page.all
        enabled: page.editable

        Repeater {
            model: Config.plugins
            RemovableRow {
                required property string modelData
                required property int index
                text: modelData.split("/").pop()
                description: modelData
                onRemoved: Config.plugins = page.without(Config.plugins, index)
            }
        }
        FormCard.FormButtonDelegate {
            text: i18n("Add Plugin…")
            description: i18n("Draws custom graphics onto the video.")
            icon.name: "list-add"
            onClicked: pluginDialog.open()
        }
        ConfigText {
            key: "ffmpegOptions"
            label: i18n("FFmpeg options for the file")
            placeholderText: "hls_list_size=3;hls_time=1"
        }
        ConfigText {
            key: "ffmpegVideoOptions"
            label: i18n("FFmpeg options for video")
            placeholderText: "rc_mode=CQP;qp=16"
        }
        ConfigText {
            key: "ffmpegAudioOptions"
            label: i18n("FFmpeg options for audio")
            placeholderText: "aac_coder=fast"
        }
        ConfigText {
            key: "extraArguments"
            label: i18n("Extra command line arguments")
        }
        ConfigSwitch {
            key: "glDebug"
            text: i18n("Log OpenGL debug messages")
        }
    }

    FormCard.FormHeader {
        visible: page.all
        title: i18nc("@title:group", "Command")
    }
    FormCard.FormCard {
        visible: page.all

        FormCard.AbstractFormDelegate {
            background: null
            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing
                Kirigami.SelectableLabel {
                    id: commandLabel
                    Layout.fillWidth: true
                    text: App.commandPreview
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    font: Kirigami.Theme.fixedWidthFont
                }
                QQC2.ToolButton {
                    Layout.alignment: Qt.AlignTop
                    icon.name: "edit-copy"
                    text: i18n("Copy")
                    display: QQC2.AbstractButton.IconOnly
                    QQC2.ToolTip.text: text
                    QQC2.ToolTip.visible: hovered
                    onClicked: App.copy(commandLabel.text)
                }
            }
        }
    }

    // Hidden settings still apply, so say so when any were changed.
    FormCard.FormCard {
        visible: App.customizedCount > 0
        enabled: page.editable
        Layout.topMargin: Kirigami.Units.gridUnit

        FormCard.FormButtonDelegate {
            text: i18n("Reset Additional Options")
            description: page.all
                ? i18np("%1 option differs from its default.", "%1 options differ from their defaults.", App.customizedCount)
                : i18np("%1 hidden option differs from its default and still applies.", "%1 hidden options differ from their defaults and still apply.", App.customizedCount)
            icon.name: "edit-reset"
            onClicked: resetDialog.open()
        }
    }

    Item {
        implicitHeight: Kirigami.Units.gridUnit
    }

    // ── Dialogs ─────────────────────────────────────────────────────────────

    data: [
        RegionPicker {
            id: regionPicker
            onPicked: region => Config.region = region
        },
        AudioSourceDialog {
            id: audioDialog
            parent: page.QQC2.Overlay.overlay
        },
        FileDialog {
            id: pluginDialog
            title: i18nc("@title:window", "Add Plugin")
            nameFilters: [i18n("Plugins (*.so)")]
            onAccepted: {
                const path = decodeURIComponent(selectedFile.toString().replace(/^file:\/\//, ""));
                if (!Config.plugins.includes(path))
                    Config.plugins = Config.plugins.concat([path]);
            }
        },
        Kirigami.PromptDialog {
            id: resetDialog
            parent: page.QQC2.Overlay.overlay
            title: i18nc("@title:window", "Reset Additional Options?")
            subtitle: i18n("Everything that is only visible with “Show all options” goes back to its default. The basic settings stay as they are.")
            standardButtons: Kirigami.Dialog.Cancel
            customFooterActions: Kirigami.Action {
                text: i18n("Reset")
                icon.name: "edit-reset"
                onTriggered: {
                    App.resetAdvanced();
                    resetDialog.close();
                }
            }
        },
        Kirigami.Dialog {
            id: logDialog
            parent: page.QQC2.Overlay.overlay
            title: i18nc("@title:window", "Recorder Log")
            preferredWidth: Kirigami.Units.gridUnit * 34
            preferredHeight: Kirigami.Units.gridUnit * 24
            padding: Kirigami.Units.largeSpacing
            standardButtons: Kirigami.Dialog.Close
            customFooterActions: Kirigami.Action {
                text: i18n("Copy")
                icon.name: "edit-copy"
                onTriggered: App.copy(Recorder.log)
            }
            Kirigami.SelectableLabel {
                text: Recorder.log
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: Kirigami.Theme.fixedWidthFont
            }
        },
        Component {
            id: aboutPage
            FormCard.AboutPage {}
        }
    ]
}
