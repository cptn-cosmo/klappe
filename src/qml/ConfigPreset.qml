// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** Common values in a combo box, plus a “Custom…” entry that reveals a text field. */
ColumnLayout {
    id: root

    required property string key
    required property string text
    required property var options
    property string description
    property string customLabel: i18n("Custom value")
    property string customPlaceholder
    property alias validator: field.validator

    readonly property string configValue: Config[key]
    readonly property int presetIndex: options.findIndex(option => option.value === configValue)
    property bool custom: false

    function sync(): void {
        // Typing a value that happens to be a preset must not close the field.
        custom = presetIndex < 0 || (custom && field.fieldActiveFocus);
        combo.currentIndex = custom ? options.length : presetIndex;
        if (!field.fieldActiveFocus)
            field.text = configValue;
    }

    spacing: 0

    onConfigValueChanged: Qt.callLater(sync)
    Component.onCompleted: sync()

    FormCard.FormComboBoxDelegate {
        id: combo

        text: root.text
        description: root.description
        textRole: "text"
        valueRole: "value"
        model: root.options.concat([{ text: i18nc("@item enter another value", "Custom…"), value: "" }])
        onActivated: index => {
            root.custom = index === root.options.length;
            if (root.custom)
                field.forceActiveFocus();
            else
                Config[root.key] = root.options[index].value;
        }
    }

    FormCard.FormTextFieldDelegate {
        id: field

        visible: root.custom
        label: root.customLabel
        placeholderText: root.customPlaceholder
        onTextChanged: {
            if (visible && acceptableInput && text !== root.configValue)
                Config[root.key] = text;
        }
        onEditingFinished: text = root.configValue
    }
}
