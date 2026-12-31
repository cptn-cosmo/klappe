# SPDX-License-Identifier: GPL-3.0-or-later

# Everything without a UI, shared with the tests.
add_library(klappe_core STATIC
    capabilities.cpp capabilities.h
    commandbuilder.cpp commandbuilder.h
    inputwatcher.cpp inputwatcher.h
    keydecoder.cpp keydecoder.h
    keystack.cpp keystack.h
    recorder.cpp recorder.h
)
set_target_properties(klappe_core PROPERTIES AUTOMOC ON)
kconfig_add_kcfg_files(klappe_core GENERATE_MOC klappeconfig.kcfgc)
target_include_directories(klappe_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(klappe_core PUBLIC ${CMAKE_SOURCE_DIR}/plugin)
target_compile_definitions(klappe_core PRIVATE KLAPPE_OVERLAY_PLUGIN="${KDE_INSTALL_FULL_LIBDIR}/klappe/klappe-overlay.so")
target_link_libraries(klappe_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::I18n
    PkgConfig::XKBCommon
)

add_executable(klappe
    main.cpp
    app.cpp app.h
    overlays.cpp overlays.h
    pointertracker.cpp pointertracker.h
)

qt_add_qml_module(klappe
    URI org.kde.klappe
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/RecorderPage.qml
        qml/Slate.qml
        qml/ClapperStick.qml
        qml/ShutterButton.qml
        qml/SlateButton.qml
        qml/SlateField.qml
        qml/SegmentedControl.qml
        qml/SettingsGroup.qml
        qml/SettingRow.qml
        qml/SourcePicker.qml
        qml/Tile.qml
        qml/RegionPicker.qml
        qml/AudioSourceDialog.qml
        qml/ConfigCombo.qml
        qml/ConfigPreset.qml
        qml/ConfigSegment.qml
        qml/ConfigSwitch.qml
        qml/ConfigText.qml
        qml/ConfigPath.qml
        qml/RemovableRow.qml
)

target_link_libraries(klappe PRIVATE
    klappe_core
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    KF6::Crash
    KF6::DBusAddons
    KF6::GlobalAccel
    KF6::I18nQml
    KF6::IconThemes
    KF6::KIOGui
    KF6::Notifications
    KF6::StatusNotifierItem
    Wayland::Client
)

install(TARGETS klappe ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
