// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.klappe.backend

/** Tiles for everything that can be captured. Screens are drawn in their real proportions. */
FormCard.AbstractFormDelegate {
    id: root

    // The stored source stays visible while it is unplugged.
    readonly property var entries: Capabilities.sources.some(source => isCurrent(source)) || !Capabilities.loaded
        ? Capabilities.sources
        : Capabilities.sources.concat([{ kind: Config.source.startsWith("/dev/") ? "camera" : "screen", text: Config.source, detail: i18nc("@info this source cannot be used now", "Not available"), value: Config.source, ratio: 16 / 9 }])
    readonly property var current: entries.find(source => isCurrent(source))

    signal regionRequested()

    function isCurrent(source: var): bool {
        // The primary screen may also have been stored by its name.
        return source.value === Config.source || (source.value === "primary" && source.text === Config.source);
    }

    focusPolicy: Qt.NoFocus
    background: null

    contentItem: GridLayout {
        columns: Math.max(2, Math.min(root.entries.length > 4 ? 4 : root.entries.length, Math.floor(root.availableWidth / (Kirigami.Units.gridUnit * 6))))
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing
        uniformCellWidths: true

        Repeater {
            model: root.entries
            Tile {
                id: tile
                required property var modelData

                Layout.fillWidth: true
                text: modelData.text
                checked: root.isCurrent(modelData)
                detail: modelData.kind === "region"
                    ? (Config.region.length > 0 ? Config.region.split("+")[0].replace("x", "×") : i18nc("@info no region selected yet", "Select…"))
                    : modelData.detail
                icon.name: modelData.kind === "window" ? "window-symbolic" : modelData.kind === "region" ? "select-rectangular-symbolic" : "camera-web-symbolic"
                pictureWidth: Kirigami.Units.gridUnit * 4
                pictureHeight: Kirigami.Units.gridUnit * 2
                picture: modelData.kind === "screen" ? screenPicture : iconPicture
                onClicked: {
                    // Clicking the region again selects a new one.
                    if (modelData.kind === "region" && (checked || Config.region.length === 0))
                        root.regionRequested();
                    if (!checked)
                        Config.source = modelData.value;
                }

                Component {
                    id: iconPicture
                    Item {
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: Kirigami.Units.iconSizes.medium
                            height: width
                            source: tile.icon.name
                            isMask: true
                            color: tile.accent
                        }
                    }
                }
                Component {
                    id: screenPicture
                    Item {
                        id: area
                        readonly property real screenHeight: Math.min(height * 0.8, width / tile.modelData.ratio)
                        Rectangle {
                            id: panel
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: area.height * 0.84 - height
                            width: height * tile.modelData.ratio
                            height: area.screenHeight
                            radius: 3
                            color: Qt.alpha(tile.accent, tile.checked ? 0.35 : 0.12)
                            border.width: 2
                            border.color: tile.accent
                            Behavior on color { ColorAnimation { duration: Kirigami.Units.longDuration } }
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.top: panel.bottom
                            width: 2
                            height: area.height * 0.1
                            color: tile.accent
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: area.height * 0.55
                            height: 2
                            radius: 1
                            color: tile.accent
                        }
                    }
                }
            }
        }
    }
}
