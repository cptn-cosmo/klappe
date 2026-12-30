// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

/** One labeled entry on the slate. */
ColumnLayout {
    id: root

    property string label
    property string value

    Layout.fillWidth: true
    Layout.preferredWidth: 1
    spacing: 0

    QQC2.Label {
        Layout.fillWidth: true
        text: root.label
        font: Kirigami.Theme.smallFont
        opacity: 0.6
        elide: Text.ElideRight
    }
    QQC2.Label {
        Layout.fillWidth: true
        text: root.value
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }
}
