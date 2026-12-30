// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

/** Common values to pick from, plus a “Custom” entry that reveals a text field. */
SettingRow {
    id: root

    required property string key
    required property var options
    /** Shows the values side by side instead of in a combo box. */
    property bool segmented: false
    property string customLabel: i18n("Custom value")
    property string customPlaceholder
    property alias validator: field.validator

    readonly property string configValue: Config[key]
    readonly property int presetIndex: options.findIndex(option => option.value === configValue)
    readonly property int shownIndex: custom ? options.length : presetIndex
    readonly property var entries: options.concat([{ text: i18nc("@item enter another value", "Custom"), value: "" }])
    property bool custom: false

    function choose(index: int): void {
        custom = index === options.length;
        if (custom) {
            field.text = configValue;
            field.forceActiveFocus();
            field.selectAll();
        } else {
            Config[key] = options[index].value;
        }
    }
    function sync(): void {
        // Typing a value that happens to be a preset must not close the field.
        custom = presetIndex < 0 || (custom && field.activeFocus);
        if (!field.activeFocus)
            field.text = configValue;
    }

    onConfigValueChanged: Qt.callLater(sync)
    onShownIndexChanged: combo.currentIndex = shownIndex
    Component.onCompleted: {
        sync();
        combo.currentIndex = shownIndex;
    }

    QQC2.TextField {
        id: field
        visible: root.custom
        Layout.preferredWidth: Kirigami.Units.gridUnit * (root.segmented ? 4 : 6)
        placeholderText: root.customPlaceholder
        color: acceptableInput ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
        Accessible.name: root.customLabel
        QQC2.ToolTip.text: root.customLabel
        QQC2.ToolTip.visible: activeFocus || hovered
        onTextEdited: {
            if (acceptableInput)
                Config[root.key] = text;
        }
        onActiveFocusChanged: {
            if (!activeFocus)
                text = root.configValue;
        }
    }
    SegmentedControl {
        visible: root.segmented
        Layout.fillWidth: true
        options: root.entries
        currentIndex: root.shownIndex
        onActivated: index => root.choose(index)
    }
    QQC2.ComboBox {
        id: combo
        visible: !root.segmented
        Layout.fillWidth: true
        Layout.preferredWidth: Kirigami.Units.gridUnit * (root.custom ? 7 : 13)
        textRole: "text"
        model: root.entries
        Accessible.name: root.text
        onActivated: index => root.choose(index)
    }
}
