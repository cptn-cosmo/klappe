// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

/** A camera shutter button. The red disc turns into a stop square while recording. */
T.AbstractButton {
    id: root

    property bool active: false
    property bool busy: false

    implicitWidth: Kirigami.Units.gridUnit * 3.5
    implicitHeight: implicitWidth
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.4
    scale: down ? 0.94 : 1
    Accessible.name: text

    Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }

    QQC2.ToolTip.text: text
    QQC2.ToolTip.visible: hovered
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

    background: Rectangle {
        radius: width / 2
        color: Qt.alpha(Kirigami.Theme.textColor, root.hovered ? 0.14 : 0.06)
        border.width: 3
        border.color: root.visualFocus ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, 0.85)
        Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
    }

    contentItem: Item {
        Rectangle {
            property real size: root.width * (root.active ? 0.38 : root.hovered ? 0.74 : 0.7)
            anchors.centerIn: parent
            width: size
            height: size
            radius: root.active ? size * 0.18 : size / 2
            color: "#e5404f"
            Behavior on size { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack } }
            Behavior on radius { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }

            SequentialAnimation on opacity {
                running: root.busy && Kirigami.Units.longDuration > 0
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: 0.35; duration: 450; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 450; easing.type: Easing.InOutSine }
            }
        }
    }
}
