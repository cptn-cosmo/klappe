// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

/** A combo box that edits the setting called `key`. */
SettingRow {
    id: root

    required property string key
    /** List of { text, value }. */
    required property var options

    readonly property string configValue: Config[key]
    // A stored value that is currently unavailable, like an unplugged camera, stays visible.
    readonly property var entries: options.some(option => option.value === configValue)
        ? options
        : options.concat([{ text: Capabilities.loaded ? i18nc("@item a setting that is not available now", "%1 (not available)", configValue) : configValue, value: configValue }])

    function sync(): void {
        combo.currentIndex = entries.findIndex(option => option.value === configValue);
    }

    onEntriesChanged: Qt.callLater(sync)
    onConfigValueChanged: Qt.callLater(sync)
    Component.onCompleted: sync()

    QQC2.ComboBox {
        id: combo
        Layout.fillWidth: true
        Layout.preferredWidth: Kirigami.Units.gridUnit * 13
        textRole: "text"
        valueRole: "value"
        model: root.entries
        Accessible.name: root.text
        onActivated: index => Config[root.key] = root.entries[index].value
    }
}
