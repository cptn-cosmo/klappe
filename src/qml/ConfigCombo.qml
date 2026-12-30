// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** A combo box that edits the setting called `key`. */
FormCard.FormComboBoxDelegate {
    id: root

    required property string key
    /** List of { text, value }. */
    required property var options

    readonly property string configValue: Config[key]
    // A stored value that is currently unavailable, like an unplugged screen, stays visible.
    readonly property var entries: options.some(option => option.value === configValue)
        ? options
        : options.concat([{ text: Capabilities.loaded ? i18nc("@item a setting that is not available now", "%1 (not available)", configValue) : configValue, value: configValue }])

    function sync(): void {
        currentIndex = entries.findIndex(option => option.value === configValue);
    }

    textRole: "text"
    valueRole: "value"
    model: entries

    onActivated: index => Config[key] = entries[index].value
    onEntriesChanged: Qt.callLater(sync)
    onConfigValueChanged: Qt.callLater(sync)
    Component.onCompleted: sync()
}
