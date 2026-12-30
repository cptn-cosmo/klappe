// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.klappe.backend

Kirigami.ApplicationWindow {
    id: root

    title: i18n("Klappe")
    width: Kirigami.Units.gridUnit * 36
    height: Kirigami.Units.gridUnit * 42
    minimumWidth: Kirigami.Units.gridUnit * 22
    minimumHeight: Kirigami.Units.gridUnit * 24

    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar
    pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.ShowBackButton
    pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn
    pageStack.initialPage: RecorderPage {}

    onClosing: close => {
        // Closing must not end a recording. The tray icon brings the window back.
        close.accepted = !Recorder.active;
        if (Recorder.active)
            root.hide();
        else
            App.quit();
    }
}
