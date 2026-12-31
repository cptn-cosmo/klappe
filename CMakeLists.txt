# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22)

project(klappe VERSION 0.4.0 LANGUAGES CXX)

set(QT_MIN_VERSION "6.6.0")
set(KF_MIN_VERSION "6.8.0")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMSetupVersion)
include(ECMInstallIcons)
include(FeatureSummary)

ecm_setup_version(${PROJECT_VERSION}
    VARIABLE_PREFIX KLAPPE
    VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/src/klappe-version.h"
)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core DBus Gui Network Qml Quick QuickControls2 Widgets)

find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    Config
    CoreAddons
    Crash
    DBusAddons
    GlobalAccel
    I18n
    IconThemes
    KIO
    Kirigami
    Notifications
    StatusNotifierItem
)

find_package(KF6KirigamiAddons 1.4.0 REQUIRED)
set_package_properties(KF6KirigamiAddons PROPERTIES
    TYPE RUNTIME
    PURPOSE "Provides the FormCard components used throughout the UI"
)

find_package(Wayland REQUIRED COMPONENTS Client)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XKBCommon REQUIRED IMPORTED_TARGET xkbcommon)
# Only headers: the plugin finds OpenGL in the recorder that loads it.
find_path(GSR_INCLUDE_DIR gsr/plugin.h REQUIRED)
find_path(GLES_INCLUDE_DIR GLES3/gl3.h REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

qt_policy(SET QTP0001 NEW)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

add_subdirectory(plugin)
add_subdirectory(src)
if(BUILD_TESTING)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)
    add_subdirectory(autotests)
endif()

install(PROGRAMS org.kde.klappe.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.kde.klappe.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES klappe.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
ecm_install_icons(ICONS icons/sc-apps-org.kde.klappe.svg DESTINATION ${KDE_INSTALL_ICONDIR} THEME hicolor)

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
