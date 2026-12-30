// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

/** A row of exclusive choices with a highlight that slides to the current one. */
Item {
    id: root

    /** List of { text, icon? }. */
    required property var options
    property int currentIndex: 0
    /** Makes all segments equally wide. */
    property bool uniform: false
    property real segmentPadding: Kirigami.Units.largeSpacing

    signal activated(int index)

    readonly property Item currentItem: repeater.count > currentIndex && currentIndex >= 0 ? repeater.itemAt(currentIndex) : null

    implicitWidth: row.implicitWidth + 6
    implicitHeight: row.implicitHeight + 6
    Accessible.role: Accessible.PageTabList

    Rectangle {
        anchors.fill: parent
        radius: Kirigami.Units.cornerRadius * 1.6
        color: Qt.alpha(Kirigami.Theme.textColor, 0.08)
    }
    Kirigami.ShadowedRectangle {
        id: highlight
        // No sliding in from the corner when the control appears.
        property bool ready: false
        visible: root.currentItem !== null
        x: row.x + (root.currentItem ? root.currentItem.x : 0)
        y: row.y
        width: root.currentItem ? root.currentItem.width : 0
        height: row.height
        radius: Kirigami.Units.cornerRadius * 1.2
        color: Kirigami.Theme.highlightColor
        shadow { size: 4; yOffset: 1; color: Qt.rgba(0, 0, 0, 0.2) }
        Timer { interval: 200; running: true; onTriggered: highlight.ready = true }
        Behavior on x { enabled: highlight.ready; NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
        Behavior on width { enabled: highlight.ready; NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
    }
    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 3
        spacing: 0
        uniformCellSizes: root.uniform
        Repeater {
            id: repeater
            model: root.options
            T.AbstractButton {
                id: segment
                required property var modelData
                required property int index
                readonly property bool current: index === root.currentIndex

                Layout.fillWidth: true
                Layout.fillHeight: true
                implicitWidth: contentItem.implicitWidth + root.segmentPadding * 2
                implicitHeight: Kirigami.Units.gridUnit * 1.6
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                text: modelData.text
                Accessible.name: text
                Accessible.role: Accessible.RadioButton
                Accessible.checkable: true
                Accessible.checked: current
                onClicked: root.activated(index)
                Keys.onLeftPressed: if (index > 0) { repeater.itemAt(index - 1).forceActiveFocus(Qt.TabFocusReason); root.activated(index - 1); }
                Keys.onRightPressed: if (index < repeater.count - 1) { repeater.itemAt(index + 1).forceActiveFocus(Qt.TabFocusReason); root.activated(index + 1); }

                background: Rectangle {
                    radius: Kirigami.Units.cornerRadius * 1.2
                    color: Qt.alpha(Kirigami.Theme.textColor, segment.hovered && !segment.current ? 0.07 : 0)
                    border.width: segment.visualFocus ? 2 : 0
                    border.color: Kirigami.Theme.focusColor
                }
                contentItem: Item {
                    implicitWidth: labelRow.implicitWidth
                    RowLayout {
                        id: labelRow
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width)
                        spacing: Kirigami.Units.smallSpacing * 1.5
                        Kirigami.Icon {
                            visible: source.toString().length > 0
                            source: segment.modelData.icon ?? ""
                            isMask: true
                            color: label.color
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: implicitWidth
                        }
                        QQC2.Label {
                            id: label
                            Layout.fillWidth: true
                            text: segment.text
                            elide: Text.ElideRight
                            color: segment.current ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                            Behavior on color { ColorAnimation { duration: Kirigami.Units.longDuration } }
                        }
                    }
                }
            }
        }
    }
}
