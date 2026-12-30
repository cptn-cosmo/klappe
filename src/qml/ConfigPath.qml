// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** Picks the file or folder stored in the setting called `key`. */
FormCard.FormButtonDelegate {
    id: root

    required property string key
    property bool folder: false
    /** Shown while nothing is chosen. Optional paths can be cleared again. */
    property string emptyText: i18nc("@info no file chosen", "None")
    property bool optional: true

    readonly property string path: Config[key]

    function toPath(url: url): string {
        return decodeURIComponent(url.toString().replace(/^file:\/\//, ""));
    }
    function toUrl(path: string): string {
        return "file://" + path.split("/").map(encodeURIComponent).join("/");
    }

    description: path.length > 0 ? path : emptyText
    icon.name: folder ? "folder-open" : "document-open"
    onClicked: {
        if (folder) {
            folderDialog.currentFolder = toUrl(path);
            folderDialog.open();
        } else {
            fileDialog.open();
        }
    }

    trailing: QQC2.ToolButton {
        visible: root.optional && root.path.length > 0
        icon.name: "edit-clear"
        text: i18nc("@action:button", "Clear")
        display: QQC2.AbstractButton.IconOnly
        QQC2.ToolTip.text: text
        QQC2.ToolTip.visible: hovered
        onClicked: Config[root.key] = ""
    }

    FolderDialog {
        id: folderDialog
        title: root.text
        onAccepted: Config[root.key] = root.toPath(selectedFolder)
    }
    FileDialog {
        id: fileDialog
        title: root.text
        onAccepted: Config[root.key] = root.toPath(selectedFile)
    }
}
