// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

/** A round secondary button. */
T.AbstractButton {
    id: root

    property bool showLabel: false
    property color checkedColor: Qt.alpha("#e5404f", 0.45)
    property color checkedIconColor: Kirigami.Theme.textColor

    implicitHeight: Kirigami.Units.gridUnit * 2.2
    implicitWidth: showLabel ? contentItem.implicitWidth + Kirigami.Units.gridUnit * 1.6 : implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.4
    scale: down ? 0.95 : 1
    icon.color: checked ? checkedIconColor : Kirigami.Theme.textColor
    Accessible.name: text

    Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration } }

    QQC2.ToolTip.text: text
    QQC2.ToolTip.visible: hovered && !showLabel
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

    background: Rectangle {
        radius: height / 2
        color: root.checked ? root.checkedColor : Qt.alpha(Kirigami.Theme.textColor, root.hovered ? 0.18 : 0.08)
        border.width: root.visualFocus ? 2 : 0
        border.color: Kirigami.Theme.highlightColor
        Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: Kirigami.Units.smallSpacing
            Kirigami.Icon {
                source: root.icon.name
                color: root.icon.color
                isMask: true
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: implicitWidth
            }
            QQC2.Label {
                visible: root.showLabel
                text: root.text
                color: Kirigami.Theme.textColor
            }
        }
    }
}
