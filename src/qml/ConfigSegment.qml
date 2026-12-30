// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.klappe.backend

/** A segmented control that edits the setting called `key`. For a few short choices. */
SettingRow {
    id: root

    required property string key
    /** List of { text, value }. */
    required property var options

    SegmentedControl {
        Layout.fillWidth: true
        options: root.options
        currentIndex: root.options.findIndex(option => option.value === Config[root.key])
        onActivated: index => Config[root.key] = root.options[index].value
    }
}
