cmake_minimum_required(VERSION 3.24)
project(kapture VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets Quick Qml QuickControls2 DBus Concurrent WaylandClient)
find_package(KF6 REQUIRED COMPONENTS GlobalAccel Notifications)
find_package(LayerShellQt REQUIRED)
find_package(KWayland REQUIRED)
find_package(KPipeWire REQUIRED)
find_package(PlasmaWaylandProtocols REQUIRED)

# QML modules loaded at runtime: without them the build would succeed and the
# app would fail on start.
include(ECMFindQmlModule)
ecm_find_qmlmodule(org.kde.kirigami REQUIRED)
ecm_find_qmlmodule(org.kde.kirigamiaddons.formcard REQUIRED)
ecm_find_qmlmodule(org.kde.kirigamiaddons.delegates REQUIRED)
ecm_find_qmlmodule(org.kde.desktop REQUIRED)

qt_standard_project_setup(REQUIRES 6.6)
qt_policy(SET QTP0004 NEW)
qt_policy(SET QTP0006 NEW)

qt_add_executable(kapture
    src/main.cpp
    src/kapture.cpp src/kapture.h
    src/config.cpp src/config.h
    src/grabber.cpp src/grabber.h
    src/windows.cpp src/windows.h
    src/session.cpp src/session.h
    src/overlay.cpp src/overlay.h
    src/annotations.cpp src/annotations.h
    src/screencast.cpp src/screencast.h
    src/recorder.cpp src/recorder.h
    src/audiodevices.cpp src/audiodevices.h
)

qt6_generate_wayland_protocol_client_sources(kapture
    FILES ${PLASMA_WAYLAND_PROTOCOLS_DIR}/zkde-screencast-unstable-v1.xml)

qt_add_qml_module(kapture
    URI Kapture
    VERSION 1.0
    NO_PLUGIN
    NO_IMPORT_SCAN # only needed for static Qt builds
    QML_FILES
        qml/Overlay.qml
        qml/Toolbar.qml
        qml/ToolButton.qml
        qml/Separator.qml
        qml/Box.qml
        qml/AudioToggle.qml
        qml/Settings.qml
)

target_include_directories(kapture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(kapture PRIVATE KAPTURE_VERSION="${PROJECT_VERSION}")

# Test hooks: D-Bus methods and environment variables for scripted UI tests.
# Never in release builds: they would let other programs take screenshots
# through Kapture without the user doing anything.
option(KAPTURE_TEST_HOOKS "Build the D-Bus test hooks (development only)" OFF)
if(KAPTURE_TEST_HOOKS)
    target_compile_definitions(kapture PRIVATE KAPTURE_TEST_HOOKS)
endif()
target_link_libraries(kapture PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Quick Qt6::Qml Qt6::QuickControls2
    Qt6::DBus Qt6::Concurrent Qt6::WaylandClient
    KF6::GlobalAccel KF6::Notifications
    LayerShellQt::Interface
    Plasma::KWaylandClient
    K::KPipeWireRecord
)

install(TARGETS kapture ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
# KWin grants the screenshot and screencast interfaces to the exact Exec path,
# so the desktop files carry the real install location.
configure_file(data/de.labystudio.kapture.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/de.labystudio.kapture.desktop @ONLY)
configure_file(data/de.labystudio.kapture-autostart.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/de.labystudio.kapture-autostart.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/de.labystudio.kapture.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/de.labystudio.kapture-autostart.desktop DESTINATION ${KDE_INSTALL_AUTOSTARTDIR})
install(FILES data/de.labystudio.kapture.svg DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
install(FILES data/kapture.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
