// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** A switch that edits the boolean setting called `key`. */
FormCard.FormSwitchDelegate {
    id: root

    required property string key

    checked: Config[key]
    onToggled: Config[key] = checked

    // Toggling replaces the binding above.
    readonly property bool configValue: Config[key]
    onConfigValueChanged: checked = configValue
}
