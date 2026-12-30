// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/** A label with a control next to it, or below it when there is little room. */
FormCard.AbstractFormDelegate {
    id: root

    property string description
    property bool stacked: width < Kirigami.Units.gridUnit * 24
    default property alias control: holder.data

    focusPolicy: Qt.NoFocus
    background: null

    contentItem: GridLayout {
        columns: root.stacked ? 1 : 2
        columnSpacing: Kirigami.Units.gridUnit
        rowSpacing: Kirigami.Units.smallSpacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing / 2
            QQC2.Label {
                Layout.fillWidth: true
                text: root.text
                wrapMode: Text.Wrap
            }
            QQC2.Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.description
                font: Kirigami.Theme.smallFont
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.Wrap
            }
        }
        RowLayout {
            id: holder
            Layout.fillWidth: root.stacked
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
        }
    }
}
