// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

/** A bar with the diagonal stripes of a clapperboard. */
Rectangle {
    id: root

    /** Which way the stripes lean. The two sticks of a clapperboard mirror each other. */
    property bool mirrored: false
    readonly property real pitch: height * 2.6

    radius: Kirigami.Units.cornerRadius / 2
    color: "#20252a"

    Shape {
        // The dark frame keeps the white stripes visible on light backgrounds.
        anchors.fill: parent
        anchors.margins: 2
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            fillColor: "#f4f6f7"
            PathSvg {
                path: {
                    const h = root.height - 4;
                    const width = root.width - 4;
                    const count = Math.max(1, Math.floor((width - h) / root.pitch));
                    const step = (width - h) / count;
                    let path = "";
                    for (let i = 0; i < count; ++i) {
                        const x = i * step + step * 0.25;
                        const top = root.mirrored ? x : x + h;
                        const bottom = root.mirrored ? x + h : x;
                        path += `M ${top} 0 L ${top + step / 2} 0 L ${bottom + step / 2} ${h} L ${bottom} ${h} Z `;
                    }
                    return path;
                }
            }
        }
    }
}
