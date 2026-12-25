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
# main.cpp gets its Q_OBJECT from this KWin macro; tell AutoMoc so it stays quiet.
list(APPEND CMAKE_AUTOMOC_MACRO_NAMES KWIN_EFFECT_FACTORY_SUPPORTED)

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
find_package(KWin 6.6 REQUIRED)

add_library(saturationeffect MODULE
	saturationeffect.cpp
	main.cpp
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
	set_tests_properties(gui-window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/tests/displays.json")
	add_test(NAME cli-read COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_read_test.sh" "${CMAKE_CURRENT_SOURCE_DIR}/kwin-saturation")
	add_executable(colorblindness-render-probe tests/colorblindness_render_probe.cpp)
	target_link_libraries(colorblindness-render-probe PRIVATE Qt6::Widgets)
	add_test(NAME colorblindness-render COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/tests/colorblindness_render_test.sh"
		$<TARGET_FILE:saturationeffect> $<TARGET_FILE:colorblindness-render-probe> "${CMAKE_CURRENT_SOURCE_DIR}/kwin-saturation")
	set_tests_properties(colorblindness-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90)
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

# Copy launcher to User's Desktop as "Digital Vibrance" (without .desktop) upon installation
set(PROJ_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
# Skipped for staged (DESTDIR) installs such as distribution packages: these
# steps change the installing user's home and the live system, not the stage.
install(CODE "
	if(NOT \"\$ENV{DESTDIR}\" STREQUAL \"\")
		return()
	endif()
	set(SOURCE_DIR \"${PROJ_SOURCE_DIR}\")
	set(USER_HOME \"\$ENV{HOME}\")
	set(USER_NAME \"\")
	if(DEFINED ENV{SUDO_USER} AND NOT \"\$ENV{SUDO_USER}\" STREQUAL \"root\")
		set(USER_NAME \"\$ENV{SUDO_USER}\")
		# Under sudo HOME is usually root's; take the invoking user's real home.
		execute_process(COMMAND getent passwd \"\${USER_NAME}\" OUTPUT_VARIABLE PASSWD_ENTRY OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
		string(REPLACE \":\" \";\" PASSWD_FIELDS \"\${PASSWD_ENTRY}\")
		list(LENGTH PASSWD_FIELDS PASSWD_FIELD_COUNT)
		if(PASSWD_FIELD_COUNT GREATER 5)
			list(GET PASSWD_FIELDS 5 USER_HOME)
		else()
			set(USER_HOME \"/home/\${USER_NAME}\")
		endif()
	endif()
	set(TARGET_DESKTOP_DIR \"\${USER_HOME}/Desktop\")

	if(EXISTS \"\${TARGET_DESKTOP_DIR}\")
		message(STATUS \"Creating Desktop launcher in \${TARGET_DESKTOP_DIR}...\")
		file(REMOVE
			\"\${TARGET_DESKTOP_DIR}/kwin-saturation-gui.desktop\"
			\"\${TARGET_DESKTOP_DIR}/KWin Saturation.desktop\"
			\"\${TARGET_DESKTOP_DIR}/Digital Vibrance.desktop\"
			\"\${TARGET_DESKTOP_DIR}/Digital Vibrance\"
		)
		file(COPY \"\${SOURCE_DIR}/kwin-saturation-gui.desktop\" DESTINATION \"\${TARGET_DESKTOP_DIR}\")
		file(RENAME \"\${TARGET_DESKTOP_DIR}/kwin-saturation-gui.desktop\" \"\${TARGET_DESKTOP_DIR}/Digital Vibrance\")
		execute_process(COMMAND chmod +x \"\${TARGET_DESKTOP_DIR}/Digital Vibrance\")
		execute_process(COMMAND gio set \"\${TARGET_DESKTOP_DIR}/Digital Vibrance\" metadata::trusted true ERROR_QUIET OUTPUT_QUIET)
		if(NOT \"\${USER_NAME}\" STREQUAL \"\" AND DEFINED ENV{SUDO_UID} AND DEFINED ENV{SUDO_GID})
			execute_process(COMMAND chown \"\$ENV{SUDO_UID}:\$ENV{SUDO_GID}\" \"\${TARGET_DESKTOP_DIR}/Digital Vibrance\")
		endif()
	endif()

	# Drop only the launcher's own cached thumbnails so its new icon shows. They
	# are named after the MD5 of the file's URI (freedesktop thumbnail spec);
	# the rest of the user's thumbnails stay.
	string(REPLACE \" \" \"%20\" LAUNCHER_URI \"file://\${TARGET_DESKTOP_DIR}/Digital Vibrance\")
	string(MD5 LAUNCHER_HASH \"\${LAUNCHER_URI}\")
	foreach(THUMBNAIL_SIZE normal large x-large xx-large)
		file(REMOVE \"\${USER_HOME}/.cache/thumbnails/\${THUMBNAIL_SIZE}/\${LAUNCHER_HASH}.png\")
	endforeach()
	if(NOT \"\${USER_NAME}\" STREQUAL \"\")
		file(REMOVE \"\${USER_HOME}/.cache/icon-cache.kcache\")
	endif()

	execute_process(COMMAND touch /usr/share/icons/hicolor ERROR_QUIET OUTPUT_QUIET)
	execute_process(COMMAND gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor ERROR_QUIET OUTPUT_QUIET)
	execute_process(COMMAND kbuildsycoca6 --noincremental ERROR_QUIET OUTPUT_QUIET)
")
