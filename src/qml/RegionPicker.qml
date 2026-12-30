// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Window
import org.kde.kirigami as Kirigami

/** Dims every screen and lets the user drag out a rectangle. */
Instantiator {
    id: root

    /** In the WxH+X+Y form gpu-screen-recorder expects. */
    signal picked(string region)

    active: false
    model: Application.screens

    delegate: Window {
        id: overlay

        required property var modelData

        screen: modelData
        x: modelData.virtualX
        y: modelData.virtualY
        width: modelData.width
        height: modelData.height
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
        color: "transparent"
        title: i18nc("@title:window", "Select Region")
        Component.onCompleted: {
            showFullScreen();
            requestActivate();
        }

        Shortcut {
            sequences: [StandardKey.Cancel]
            onActivated: root.active = false
        }

        MouseArea {
            id: mouse

            property point origin
            readonly property rect selection: {
                const x = Math.max(0, Math.min(origin.x, mouseX));
                const y = Math.max(0, Math.min(origin.y, mouseY));
                const right = Math.min(width, Math.max(origin.x, mouseX));
                const bottom = Math.min(height, Math.max(origin.y, mouseY));
                return Qt.rect(Math.round(x), Math.round(y), Math.round(right - x), Math.round(bottom - y));
            }
            readonly property bool valid: selection.width >= 16 && selection.height >= 16

            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.CrossCursor
            onPressed: event => {
                if (event.button === Qt.RightButton)
                    root.active = false;
                else
                    origin = Qt.point(event.x, event.y);
            }
            onReleased: event => {
                if (event.button !== Qt.LeftButton || !valid)
                    return;
                const x = overlay.modelData.virtualX + selection.x;
                const y = overlay.modelData.virtualY + selection.y;
                root.picked(`${selection.width}x${selection.height}+${x}+${y}`);
                root.active = false;
            }
        }

        // Four shades around the selection keep the selection itself clear.
        component Shade: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.5)
        }
        Item {
            id: frame
            visible: mouse.pressed
            x: visible ? mouse.selection.x : 0
            y: visible ? mouse.selection.y : 0
            width: visible ? mouse.selection.width : 0
            height: visible ? mouse.selection.height : 0
        }
        Shade { width: parent.width; height: frame.y }
        Shade { y: frame.y + frame.height; width: parent.width; height: parent.height - y }
        Shade { y: frame.y; width: frame.x; height: frame.height }
        Shade { x: frame.x + frame.width; y: frame.y; width: parent.width - x; height: frame.height }
        Rectangle {
            anchors.fill: frame
            anchors.margins: -border.width
            visible: frame.visible
            color: "transparent"
            border.color: Kirigami.Theme.highlightColor
            border.width: 2
        }

        QQC2.Label {
            anchors.centerIn: parent
            padding: Kirigami.Units.largeSpacing
            color: "white"
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.4
            text: mouse.pressed ? `${mouse.selection.width} × ${mouse.selection.height}` : i18n("Drag to select a region. Press Esc to cancel.")
            background: Rectangle {
                color: Qt.rgba(0, 0, 0, 0.7)
                radius: Kirigami.Units.cornerRadius
            }
        }
    }
}
