// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

/** The clapperboard: status, timecode and controls. It claps when recording starts. */
Item {
    id: root

    /** Short description of what is captured. */
    property string sourceText

    readonly property string mode: Recorder.active ? Recorder.mode : Config.mode
    readonly property bool running: Recorder.state === Recorder.Running
    readonly property bool paused: Recorder.state === Recorder.Paused
    readonly property bool closed: running || paused
    readonly property bool wide: width > Kirigami.Units.gridUnit * 26

    readonly property real stickHeight: Kirigami.Units.gridUnit * 0.9
    readonly property real openAngle: -3.5

    function timecode(seconds: int): string {
        const two = number => String(number).padStart(2, "0");
        return two(Math.floor(seconds / 3600)) + ":" + two(Math.floor(seconds / 60) % 60) + ":" + two(seconds % 60);
    }

    implicitHeight: board.y + board.height
    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.Complementary

    onClosedChanged: {
        clap.stop();
        open.stop();
        if (closed)
            clap.start();
        else
            open.start();
    }

    SequentialAnimation {
        id: clap
        NumberAnimation { target: stick; property: "rotation"; to: root.openAngle * 1.25; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutQuad }
        NumberAnimation { target: stick; property: "rotation"; to: 0; duration: Kirigami.Units.shortDuration; easing.type: Easing.InQuad }
        NumberAnimation { target: stick; property: "rotation"; to: root.openAngle * 0.18; duration: Kirigami.Units.shortDuration * 0.7; easing.type: Easing.OutQuad }
        NumberAnimation { target: stick; property: "rotation"; to: 0; duration: Kirigami.Units.shortDuration * 0.7; easing.type: Easing.InQuad }
    }
    NumberAnimation {
        id: open
        target: stick
        property: "rotation"
        to: root.openAngle
        duration: Kirigami.Units.veryLongDuration
        easing.type: Easing.OutBack
    }

    ClapperStick {
        id: stick
        // Room for the raised end.
        y: Math.ceil(root.width * Math.sin(-root.openAngle * Math.PI / 180))
        width: parent.width
        height: root.stickHeight
        transformOrigin: Item.BottomLeft
        rotation: root.closed ? 0 : root.openAngle
        antialiasing: true
        Component.onCompleted: rotation = rotation // The animations take over from the binding.
    }

    Kirigami.ShadowedRectangle {
        id: board
        y: stick.y + stick.height
        width: parent.width
        height: content.implicitHeight + lowerStick.height + Kirigami.Units.gridUnit * 1.6
        color: Kirigami.Theme.backgroundColor
        corners {
            topLeftRadius: Kirigami.Units.cornerRadius / 2
            topRightRadius: Kirigami.Units.cornerRadius / 2
            bottomLeftRadius: Kirigami.Units.cornerRadius * 2
            bottomRightRadius: Kirigami.Units.cornerRadius * 2
        }
        shadow {
            size: Kirigami.Units.gridUnit * 0.7
            yOffset: 2
            color: Qt.rgba(0, 0, 0, 0.25)
        }

        ClapperStick {
            id: lowerStick
            width: parent.width
            height: root.stickHeight
            mirrored: true
        }

        ColumnLayout {
            id: content
            anchors {
                top: lowerStick.bottom
                left: parent.left
                right: parent.right
                margins: Kirigami.Units.gridUnit * 0.8
                leftMargin: Kirigami.Units.gridUnit * 1.1
                rightMargin: Kirigami.Units.gridUnit * 1.1
            }
            spacing: Kirigami.Units.largeSpacing

            RowLayout {
                spacing: Kirigami.Units.largeSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    RowLayout {
                        spacing: Kirigami.Units.smallSpacing
                        Rectangle {
                            visible: Recorder.active
                            implicitWidth: Kirigami.Units.gridUnit * 0.5
                            implicitHeight: implicitWidth
                            radius: width / 2
                            color: root.paused ? Kirigami.Theme.neutralTextColor : "#e5404f"
                            SequentialAnimation on opacity {
                                running: root.running && Kirigami.Units.longDuration > 0
                                loops: Animation.Infinite
                                alwaysRunToEnd: true
                                NumberAnimation { to: 0.3; duration: 900; easing.type: Easing.InOutSine }
                                NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            opacity: 0.85
                            text: {
                                switch (Recorder.state) {
                                case Recorder.Starting:
                                    return i18n("Starting…");
                                case Recorder.Stopping:
                                    return i18n("Finishing…");
                                case Recorder.Paused:
                                    return i18n("Paused");
                                case Recorder.Running:
                                    if (Recorder.sideRecording)
                                        return root.mode === "stream" ? i18n("Live, recording to file") : i18n("Replay is on, recording to file");
                                    return root.mode === "replay" ? i18n("Replay is on") : root.mode === "stream" ? i18n("Live") : i18n("Recording");
                                }
                                return i18n("Ready");
                            }
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: root.timecode(Recorder.active ? Recorder.elapsed : 0)
                        font.family: Kirigami.Theme.fixedWidthFont.family
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * (root.wide ? 2.6 : 1.9)
                        font.weight: Font.Medium
                        opacity: root.closed ? 1 : 0.45
                        Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
                    }
                }

                SlateButton {
                    visible: Recorder.active && root.mode === "record"
                    enabled: root.closed
                    icon.name: root.paused ? "media-playback-start-symbolic" : "media-playback-pause-symbolic"
                    text: root.paused ? i18n("Resume") : i18n("Pause")
                    onClicked: Recorder.togglePause()
                }
                SlateButton {
                    visible: Recorder.active && root.mode !== "record"
                    enabled: root.running
                    checked: Recorder.sideRecording
                    icon.name: Recorder.sideRecording ? "media-playback-stop-symbolic" : "media-record-symbolic"
                    text: Recorder.sideRecording ? i18n("Stop Recording to File") : i18n("Also Record to File")
                    onClicked: Recorder.toggleSideRecording()
                }
                SlateButton {
                    id: partButton
                    visible: Recorder.active && root.mode === "replay"
                    enabled: root.running && !Recorder.savingReplay
                    icon.name: "chronometer-symbolic"
                    text: i18n("Save Only the Last…")
                    onClicked: partMenu.popup(partButton, 0, partButton.height)
                    QQC2.Menu {
                        id: partMenu
                        QQC2.MenuItem { text: i18n("Last 10 Seconds"); onTriggered: Recorder.saveReplay(10) }
                        QQC2.MenuItem { text: i18n("Last 30 Seconds"); onTriggered: Recorder.saveReplay(30) }
                        QQC2.MenuItem { text: i18n("Last Minute"); onTriggered: Recorder.saveReplay(60) }
                        QQC2.MenuItem { text: i18n("Last 5 Minutes"); onTriggered: Recorder.saveReplay(300) }
                    }
                }
                SlateButton {
                    visible: Recorder.active && root.mode === "replay"
                    enabled: root.running && !Recorder.savingReplay
                    showLabel: root.wide
                    icon.name: "document-save-symbolic"
                    text: Recorder.savingReplay ? i18n("Saving…") : i18n("Save Replay")
                    onClicked: Recorder.saveReplay()
                }
                ShutterButton {
                    Layout.leftMargin: Kirigami.Units.smallSpacing
                    enabled: Capabilities.installed && Recorder.state !== Recorder.Stopping
                    active: Recorder.active
                    busy: Recorder.state === Recorder.Starting || Recorder.state === Recorder.Stopping
                    text: Recorder.active ? i18n("Stop")
                        : root.mode === "replay" ? i18n("Start Replay")
                        : root.mode === "stream" ? i18n("Go Live")
                        : i18n("Record")
                    onClicked: Recorder.toggle()
                }
            }

            // How full the replay buffer is. Otherwise a plain divider.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 2
                radius: 1
                color: Qt.alpha(Kirigami.Theme.textColor, 0.18)
                Rectangle {
                    readonly property real fill: root.mode === "replay" && root.closed ? Math.min(1, Recorder.elapsed / Number(Config.replaySeconds)) : 0
                    height: parent.height
                    width: parent.width * fill
                    radius: 1
                    color: Kirigami.Theme.highlightColor
                    Behavior on width { NumberAnimation { duration: 1000 } }
                }
            }

            RowLayout {
                spacing: Kirigami.Units.largeSpacing
                SlateField {
                    label: i18n("Source")
                    value: root.sourceText
                }
                SlateField {
                    label: i18n("Frame rate")
                    value: i18n("%1 fps", root.closed && Recorder.fps > 0 ? Recorder.fps : Config.fps)
                }
                SlateField {
                    label: i18n("Sound")
                    value: {
                        const parts = [];
                        if (Config.desktopAudio)
                            parts.push(i18nc("@info short for desktop audio", "Desktop"));
                        if (Config.microphone)
                            parts.push(i18nc("@info short for microphone", "Mic"));
                        if (Config.extraAudio.length > 0)
                            parts.push(i18nc("@info number of additional audio sources", "%1 more", Config.extraAudio.length));
                        return parts.length > 0 ? parts.join(" + ") : i18nc("@info no audio is recorded", "Off");
                    }
                }
            }
        }
    }
}
