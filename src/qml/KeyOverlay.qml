// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.layershell as LayerShell
import org.kde.klappe.backend

/** Shows the latest key presses at the bottom of what is being recorded. Lets all input through. */
Window {
    id: root

    /** The recorded region in global coordinates, if there is one. */
    readonly property var region: {
        const match = Config.source === "region" && Config.customSource.length === 0
            ? Config.region.match(/^(\d+)x(\d+)\+(-?\d+)\+(-?\d+)$/) : null;
        return match ? Qt.rect(match[3], match[4], match[1], match[2]) : null;
    }
    /** The recorded screen, or undefined if only the portal knows. */
    readonly property var target: {
        if (region) {
            const x = region.x + region.width / 2;
            const y = region.y + region.height / 2;
            return Application.screens.find(screen => x >= screen.virtualX && x < screen.virtualX + screen.width
                && y >= screen.virtualY && y < screen.virtualY + screen.height);
        }
        // The first screen is the primary one.
        return Config.source === "primary" ? Application.screens[0] : Application.screens.find(screen => screen.name === Config.source);
    }
    readonly property int maximumPresses: 5
    readonly property int maximumText: 24

    function add(keys: var, typed: bool): void {
        const label = typed ? keys[0].replace(" ", "\u00a0") : keys.join("\n");
        const last = presses.count > 0 ? presses.get(presses.count - 1) : null;
        fade.stop();
        row.opacity = 1;
        idle.restart();
        if (last && typed && last.typed)
            presses.setProperty(presses.count - 1, "label", (last.label + label).slice(-maximumText));
        else if (last && !typed && !last.typed && last.label === label)
            presses.setProperty(presses.count - 1, "repeats", last.repeats + 1);
        else
            presses.append({ label: label, typed: typed, repeats: 1 });
        if (presses.count > maximumPresses)
            presses.remove(0);
    }

    transientParent: null
    screen: target ?? Application.screens[0]
    title: i18nc("@title:window", "Pressed Keys")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus | Qt.ToolTip
    color: "transparent"
    width: region ? region.width : Math.min(screen.width, Kirigami.Units.gridUnit * 60)
    height: Kirigami.Units.gridUnit * 5
    // Used where there is no layer shell, which is on X11.
    x: region ? region.x : screen.virtualX + (screen.width - width) / 2
    y: (region ? region.y + region.height : screen.virtualY + screen.height) - height
    // Not there at all while there is nothing to show, so that games can bypass the compositor.
    visible: presses.count > 0

    LayerShell.Window.scope: "klappe-keys"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.activateOnShow: false
    LayerShell.Window.wantsToBeOnActiveScreen: !target
    LayerShell.Window.anchors: region ? LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft : LayerShell.Window.AnchorBottom
    // Regions are placed on the bare screen; otherwise stay clear of panels.
    LayerShell.Window.exclusionZone: region ? -1 : 0
    LayerShell.Window.margins.left: region && target ? region.x - target.virtualX : 0
    LayerShell.Window.margins.bottom: region && target ? target.virtualY + target.height - region.y - region.height : 0

    Connections {
        target: Overlays
        function onKeyPressed(keys: list<string>, typed: bool): void {
            root.add(keys, typed);
        }
    }
    ListModel {
        id: presses
    }
    Timer {
        id: idle
        interval: 1800
        onTriggered: fade.start()
    }
    NumberAnimation {
        id: fade
        target: row
        property: "opacity"
        to: 0
        duration: 250
        onFinished: presses.clear()
    }

    component Cap: Rectangle {
        property alias text: label.text

        implicitWidth: Math.max(implicitHeight, label.implicitWidth + Kirigami.Units.gridUnit * 1.2)
        implicitHeight: Kirigami.Units.gridUnit * 2.6
        radius: Kirigami.Units.gridUnit * 0.4
        // The same in every color scheme, to stay readable on any video.
        color: Qt.rgba(0.1, 0.1, 0.12, 0.88)
        border.color: Qt.rgba(1, 1, 1, 0.3)
        Text {
            id: label
            anchors.centerIn: parent
            color: "white"
            textFormat: Text.PlainText
            font.family: Kirigami.Theme.defaultFont.family
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.6
            font.weight: Font.DemiBold
        }
    }

    Row {
        id: row
        // The newest press stays in view when there is not enough room.
        x: Math.min((root.width - width) / 2, root.width - width - Kirigami.Units.gridUnit)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Kirigami.Units.gridUnit
        spacing: Kirigami.Units.gridUnit

        Repeater {
            model: presses
            Row {
                id: press
                required property string label
                required property bool typed
                required property int repeats

                spacing: Kirigami.Units.smallSpacing

                onRepeatsChanged: pop.restart()
                Component.onCompleted: pop.restart()
                NumberAnimation {
                    id: pop
                    target: press
                    property: "scale"
                    from: 1.15
                    to: 1
                    duration: 150
                    easing.type: Easing.OutCubic
                }

                Repeater {
                    model: press.typed ? [press.label] : press.label.split("\n")
                    Cap {
                        required property string modelData
                        text: modelData
                    }
                }
                Cap {
                    visible: press.repeats > 1
                    border.width: 0
                    text: i18nc("@info how often a key was pressed", "×%1", press.repeats)
                }
            }
        }
    }
}
