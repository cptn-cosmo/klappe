// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** A text field that edits the setting called `key`. */
FormCard.FormTextFieldDelegate {
    id: root

    required property string key
    readonly property string configValue: Config[key]

    onTextChanged: {
        if (text !== configValue)
            Config[key] = text;
    }
    onConfigValueChanged: {
        if (text !== configValue)
            text = configValue;
    }
    Component.onCompleted: text = configValue
}
