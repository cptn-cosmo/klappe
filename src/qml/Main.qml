// SPDX-License-Identifier: GPL-3.0-or-later

import QtQml
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

Kirigami.ApplicationWindow {
    id: root

    title: i18n("Klappe")
    width: Kirigami.Units.gridUnit * 34
    height: Kirigami.Units.gridUnit * 46
    minimumWidth: Kirigami.Units.gridUnit * 22
    minimumHeight: Kirigami.Units.gridUnit * 24

    // The slate takes the place of a toolbar.
    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.None
    pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn
    pageStack.initialPage: RecorderPage {}

    Instantiator {
        active: Overlays.showingKeys
        delegate: KeyOverlay {}
    }

    onClosing: close => {
        // Closing must not end a recording. The tray icon brings the window back.
        close.accepted = !Recorder.active;
        if (Recorder.active)
            root.hide();
        else
            App.quit();
    }
}
