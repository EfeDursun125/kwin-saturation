# SPDX-FileCopyrightText: 2026 EfeDursun125
#
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.16)
project(kwin-saturation-effect VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(QT_MAJOR_VERSION 6)
set(QT_DEFAULT_MAJOR_VERSION 6)

find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)

find_package(Qt6 6.0 REQUIRED COMPONENTS Core Gui Widgets DBus Svg Network)
find_package(KF6Config REQUIRED)

# KWin development headers/CMake config and transitive dependencies.
# On Arch/CachyOS, KWin's Vulkan dependency check requires vulkan-headers.
find_package(KWin 6.0 REQUIRED)

# KWin's effect API changed in 6.6 (Region replaced QRegion in drawWindow) and
# in 6.8 (drawWindow returns bool). The .90 beta tags already carry the changes.
if(KWin_VERSION VERSION_LESS 6.5.90)
	set(KWIN_SATURATION_REGION_TYPE QRegion)
	set(KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL 0)
elseif(KWin_VERSION VERSION_LESS 6.7.90)
	set(KWIN_SATURATION_REGION_TYPE Region)
	set(KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL 0)
else()
	set(KWIN_SATURATION_REGION_TYPE Region)
	set(KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL 1)
endif()
message(STATUS "Building against KWin ${KWin_VERSION}")

add_library(saturationeffect MODULE
	saturationeffect.cpp
	main.cpp
)

target_compile_definitions(saturationeffect PRIVATE
	KWIN_SATURATION_REGION_TYPE=${KWIN_SATURATION_REGION_TYPE}
	KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL=${KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL}
)

target_link_libraries(saturationeffect
	PRIVATE
		Qt6::Core
		Qt6::Gui
		KF6::ConfigCore
		KWin::kwin
)

# make metadata.json available to moc (Q_PLUGIN_METADATA ... FILE "metadata.json")
# so it gets embedded into the plugin binary
configure_file(metadata.json ${CMAKE_CURRENT_BINARY_DIR}/metadata.json COPYONLY)

install(TARGETS saturationeffect
	DESTINATION ${KDE_INSTALL_PLUGINDIR}/kwin/effects/plugins
)

add_executable(kwin-saturation-gui
	gui_main.cpp
	gui_window.cpp
	application_theme.cpp
	saturation_window.ui
	effect_status_monitor.cpp
	resources.qrc
)

target_link_libraries(kwin-saturation-gui
	PRIVATE
		Qt6::Core
		Qt6::Gui
		Qt6::Widgets
		Qt6::DBus
		Qt6::Svg
		Qt6::Network
		KF6::ConfigCore
)

option(BUILD_TESTING "Build effect status tests" OFF)
if(BUILD_TESTING)
	find_package(Qt6 REQUIRED COMPONENTS Test)
	find_program(DBUS_RUN_SESSION dbus-run-session)
	if(NOT DBUS_RUN_SESSION)
		message(FATAL_ERROR "dbus-run-session is required to run the effect status tests")
	endif()
	enable_testing()
	add_executable(effect-status-test tests/effect_status_monitor_test.cpp effect_status_monitor.cpp)
	target_include_directories(effect-status-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(effect-status-test PRIVATE Qt6::Test Qt6::DBus)
	add_test(NAME effect-status COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:effect-status-test>)
	add_executable(gui-window-test tests/gui_window_test.cpp gui_window.cpp application_theme.cpp effect_status_monitor.cpp resources.qrc)
	target_include_directories(gui-window-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(gui-window-test PRIVATE Qt6::Test Qt6::Widgets Qt6::DBus Qt6::Svg Qt6::Network KF6::ConfigCore)
	add_test(NAME gui-window COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:gui-window-test>)
	set_tests_properties(gui-window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Install executable
install(TARGETS kwin-saturation-gui
	DESTINATION ${KDE_INSTALL_BINDIR}
)

install(PROGRAMS kwin-saturation
	DESTINATION ${KDE_INSTALL_BINDIR}
)

# Install desktop file to system applications menu
install(FILES kwin-saturation-gui.desktop
	DESTINATION ${KDE_INSTALL_APPDIR}
)

# Install icon across standard theme resolutions and pixmaps
set(ICON_SIZES scalable 256x256 128x128 64x64 48x48 32x32)
foreach(SIZE ${ICON_SIZES})
	install(FILES kwin-saturation.svg
		DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/${SIZE}/apps
		RENAME kwin-saturation.svg
	)
endforeach()

install(FILES kwin-saturation.svg
	DESTINATION ${KDE_INSTALL_DATADIR}/pixmaps
	RENAME kwin-saturation.svg
)

# Copy launcher to User's Desktop as "Digital Vibrance" (without .desktop) upon installation.
# This touches the installing user's home directory and the running system's
# caches, so it is optional and always skipped for staged (DESTDIR) installs.
# The comment line above is used as a marker by older PKGBUILD revisions.
option(INSTALL_DESKTOP_SHORTCUT "Create a Digital Vibrance launcher on the installing user's desktop and refresh icon caches" ON)
if(INSTALL_DESKTOP_SHORTCUT)
	install(CODE "
		set(KWIN_SATURATION_SOURCE_DIR \"${CMAKE_CURRENT_SOURCE_DIR}\")
		set(KWIN_SATURATION_ICONDIR \"${KDE_INSTALL_ICONDIR}\")
	")
	install(SCRIPT cmake/InstallDesktopShortcut.cmake)
endif()
