// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigamiaddons.formcard as FormCard

/** One entry of a list setting. */
FormCard.FormTextDelegate {
    id: root

    signal removed()

    trailing: QQC2.ToolButton {
        icon.name: "list-remove"
        text: i18nc("@action:button %1 is a list entry", "Remove %1", root.text)
        display: QQC2.AbstractButton.IconOnly
        QQC2.ToolTip.text: text
        QQC2.ToolTip.visible: hovered
        onClicked: root.removed()
    }
}
