// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/** A titled card that fades in when it appears. */
ColumnLayout {
    id: root

    property string title
    property bool shown: true
    property bool editable: true
    default property alias delegates: card.delegates

    Layout.fillWidth: true
    spacing: 0
    visible: shown

    onShownChanged: if (shown) appear.restart()

    transform: Translate { id: shift }
    ParallelAnimation {
        id: appear
        NumberAnimation { target: root; property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration * 1.5; easing.type: Easing.OutCubic }
        NumberAnimation { target: shift; property: "y"; from: Kirigami.Units.gridUnit; to: 0; duration: Kirigami.Units.longDuration * 1.5; easing.type: Easing.OutCubic }
    }

    FormCard.FormHeader {
        visible: root.title.length > 0
        title: root.title
    }
    FormCard.FormCard {
        id: card
        enabled: root.editable
        Layout.topMargin: root.title.length > 0 ? 0 : Kirigami.Units.gridUnit
    }
}
