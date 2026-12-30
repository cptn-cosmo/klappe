// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** Adds a device or an application to the recorded audio. */
Kirigami.Dialog {
    id: root

    function add(source: string): void {
        if (!Config.extraAudio.includes(source))
            Config.extraAudio = Config.extraAudio.concat([source]);
        close();
    }

    title: i18nc("@title:window", "Add Audio Source")
    preferredWidth: Kirigami.Units.gridUnit * 24
    maximumHeight: Kirigami.Units.gridUnit * 28
    standardButtons: Kirigami.Dialog.Cancel

    onAboutToShow: Capabilities.refreshAudio()

    ColumnLayout {
        spacing: 0

        Kirigami.ListSectionHeader {
            Layout.fillWidth: true
            text: i18nc("@title:group", "Applications")
        }
        Repeater {
            model: Capabilities.audioApplications
            FormCard.FormButtonDelegate {
                required property string modelData
                text: modelData
                icon.name: "audio-volume-high"
                onClicked: root.add("app:" + modelData)
            }
        }
        FormCard.FormTextFieldDelegate {
            id: appField
            label: i18n("Another application")
            description: i18n("Also works when it is not playing anything yet.")
            placeholderText: i18n("Name, such as Firefox")
            onAccepted: addButton.clicked()
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.rightMargin: Kirigami.Units.largeSpacing
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            QQC2.Button {
                text: i18n("Add All Except This")
                enabled: addButton.enabled
                onClicked: {
                    root.add("app-inverse:" + appField.text.trim());
                    appField.text = "";
                }
            }
            QQC2.Button {
                id: addButton
                text: i18n("Add")
                icon.name: "list-add"
                enabled: appField.text.trim().length > 0
                onClicked: {
                    if (!enabled)
                        return;
                    root.add("app:" + appField.text.trim());
                    appField.text = "";
                }
            }
        }

        Kirigami.ListSectionHeader {
            Layout.fillWidth: true
            text: i18nc("@title:group", "Devices")
        }
        Repeater {
            model: Capabilities.audioDevices
            FormCard.FormButtonDelegate {
                required property var modelData
                text: modelData.text
                icon.name: modelData.value.endsWith(".monitor") ? "audio-speakers-symbolic" : "audio-input-microphone-symbolic"
                onClicked: root.add(modelData.value)
            }
        }
    }
}
