// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

/** Status and controls, always in reach below the settings. */
QQC2.ToolBar {
    id: root

    readonly property string mode: Recorder.active ? Recorder.mode : Config.mode
    readonly property bool running: Recorder.state === Recorder.Running
    readonly property bool paused: Recorder.state === Recorder.Paused

    function formatTime(seconds: int): string {
        const two = number => String(number).padStart(2, "0");
        const hours = Math.floor(seconds / 3600);
        const rest = two(Math.floor(seconds / 60) % 60) + ":" + two(seconds % 60);
        return hours > 0 ? hours + ":" + rest : rest;
    }

    position: QQC2.ToolBar.Footer
    padding: Kirigami.Units.largeSpacing

    contentItem: RowLayout {
        spacing: Kirigami.Units.largeSpacing

        Rectangle {
            id: dot
            implicitWidth: Kirigami.Units.gridUnit * 0.7
            implicitHeight: implicitWidth
            radius: width / 2
            color: root.running ? Kirigami.Theme.negativeTextColor : root.paused ? Kirigami.Theme.neutralTextColor : Kirigami.Theme.disabledTextColor
            SequentialAnimation on opacity {
                running: root.running && Kirigami.Units.longDuration > 0
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: 0.35; duration: 900; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
            }
        }

        ColumnLayout {
            spacing: 0
            Layout.fillWidth: true
            Kirigami.Heading {
                Layout.fillWidth: true
                level: 2
                elide: Text.ElideRight
                font.features: { "tnum": 1 }
                text: {
                    switch (Recorder.state) {
                    case Recorder.Starting:
                        return i18n("Starting…");
                    case Recorder.Stopping:
                        return i18n("Finishing…");
                    case Recorder.Running:
                    case Recorder.Paused:
                        return root.formatTime(Recorder.elapsed);
                    }
                    return i18n("Ready");
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                visible: text.length > 0
                elide: Text.ElideRight
                font: Kirigami.Theme.smallFont
                color: Kirigami.Theme.disabledTextColor
                text: {
                    if (root.paused)
                        return i18n("Paused");
                    if (!root.running)
                        return "";
                    const what = Recorder.sideRecording ? i18n("Recording to file")
                        : root.mode === "replay" ? i18n("Replay buffer")
                        : root.mode === "stream" ? i18n("Live")
                        : i18n("Recording");
                    return Recorder.fps > 0 ? i18nc("%1 is a status like Recording", "%1, %2 fps", what, Recorder.fps) : what;
                }
            }
        }

        QQC2.ToolButton {
            visible: Recorder.active && root.mode === "record"
            enabled: root.running || root.paused
            icon.name: root.paused ? "media-playback-start" : "media-playback-pause"
            text: root.paused ? i18n("Resume") : i18n("Pause")
            onClicked: Recorder.togglePause()
        }

        QQC2.ToolButton {
            visible: Recorder.active && root.mode !== "record"
            enabled: root.running
            checked: Recorder.sideRecording
            icon.name: Recorder.sideRecording ? "media-playback-stop" : "media-record"
            text: Recorder.sideRecording ? i18n("Stop File") : i18n("Record to File")
            display: root.width < Kirigami.Units.gridUnit * 30 ? QQC2.AbstractButton.IconOnly : QQC2.AbstractButton.TextBesideIcon
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: i18n("Record to a file while this keeps running")
            onClicked: Recorder.toggleSideRecording()
        }

        QQC2.Button {
            visible: Recorder.active && root.mode === "replay"
            enabled: root.running && !Recorder.savingReplay
            icon.name: "document-save"
            text: Recorder.savingReplay ? i18n("Saving…") : i18n("Save Replay")
            onClicked: Recorder.saveReplay()
        }
        QQC2.ToolButton {
            id: partButton
            visible: Recorder.active && root.mode === "replay"
            enabled: root.running && !Recorder.savingReplay
            icon.name: "arrow-down"
            text: i18n("Save Only the Last…")
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: text
            onClicked: partMenu.popup(partButton, 0, -partMenu.height)
            QQC2.Menu {
                id: partMenu
                QQC2.MenuItem { text: i18n("Last 10 Seconds"); onTriggered: Recorder.saveReplay(10) }
                QQC2.MenuItem { text: i18n("Last 30 Seconds"); onTriggered: Recorder.saveReplay(30) }
                QQC2.MenuItem { text: i18n("Last Minute"); onTriggered: Recorder.saveReplay(60) }
                QQC2.MenuItem { text: i18n("Last 5 Minutes"); onTriggered: Recorder.saveReplay(300) }
            }
        }

        QQC2.Button {
            id: mainButton
            enabled: Capabilities.installed && Recorder.state !== Recorder.Stopping
            icon.name: Recorder.active ? "media-playback-stop" : "media-record"
            icon.color: Recorder.active ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
            text: Recorder.active ? i18n("Stop")
                : root.mode === "replay" ? i18n("Start Replay")
                : root.mode === "stream" ? i18n("Go Live")
                : i18n("Record")
            leftPadding: Kirigami.Units.gridUnit
            rightPadding: Kirigami.Units.gridUnit
            topPadding: Kirigami.Units.mediumSpacing * 1.5
            bottomPadding: topPadding
            font.bold: true
            onClicked: Recorder.toggle()
        }
    }
}
