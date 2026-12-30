// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

/** A selectable tile with a picture, a title and a detail. */
T.AbstractButton {
    id: root

    property string detail
    /** Beside the text instead of above it. */
    property bool horizontal: false
    property Component picture: Kirigami.Icon {
        source: root.icon.name
        isMask: true
        color: root.accent
    }
    property real pictureWidth: Kirigami.Units.iconSizes.medium
    property real pictureHeight: Kirigami.Units.iconSizes.medium

    readonly property color accent: checked ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor

    padding: Kirigami.Units.largeSpacing
    implicitWidth: contentItem.implicitWidth + leftPadding + rightPadding
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: down ? 0.97 : 1
    Accessible.name: detail.length > 0 ? text + ", " + detail : text
    Accessible.checkable: true
    Accessible.checked: checked

    Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }

    background: Rectangle {
        radius: Kirigami.Units.cornerRadius * 1.6
        color: root.checked ? Qt.alpha(Kirigami.Theme.highlightColor, root.hovered ? 0.22 : 0.16)
                            : Qt.alpha(Kirigami.Theme.textColor, root.hovered ? 0.1 : 0.05)
        border.width: root.checked || root.visualFocus ? 2 : 0
        border.color: root.visualFocus ? Kirigami.Theme.focusColor : Kirigami.Theme.highlightColor
        Behavior on color { ColorAnimation { duration: Kirigami.Units.longDuration } }
    }

    contentItem: GridLayout {
        columns: root.horizontal ? 2 : 1
        rowSpacing: Kirigami.Units.smallSpacing
        columnSpacing: Kirigami.Units.largeSpacing

        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.pictureWidth
            Layout.preferredHeight: root.pictureHeight
            Loader {
                anchors.fill: parent
                sourceComponent: root.picture
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            QQC2.Label {
                Layout.fillWidth: true
                text: root.text
                font.weight: Font.DemiBold
                horizontalAlignment: root.horizontal ? Text.AlignLeft : Text.AlignHCenter
                elide: Text.ElideRight
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: root.detail
                font: Kirigami.Theme.smallFont
                color: Kirigami.Theme.disabledTextColor
                horizontalAlignment: root.horizontal ? Text.AlignLeft : Text.AlignHCenter
                elide: Text.ElideRight
            }
        }
    }
}
