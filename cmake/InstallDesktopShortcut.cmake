# SPDX-FileCopyrightText: 2026 EfeDursun125
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs at install time (install(SCRIPT)). Creates a "Digital Vibrance" launcher
# on the installing user's desktop and refreshes icon caches. Expects
# KWIN_SATURATION_SOURCE_DIR and KWIN_SATURATION_ICONDIR to be set.

if(NOT "$ENV{DESTDIR}" STREQUAL "")
	message(STATUS "DESTDIR is set; skipping desktop launcher and cache refresh.")
	return()
endif()

# Work out which user ran the privileged install (sudo, doas or pkexec).
set(_user "")
if(DEFINED ENV{SUDO_USER} AND NOT "$ENV{SUDO_USER}" STREQUAL "root")
	set(_user "$ENV{SUDO_USER}")
elseif(DEFINED ENV{DOAS_USER} AND NOT "$ENV{DOAS_USER}" STREQUAL "root")
	set(_user "$ENV{DOAS_USER}")
endif()

set(_passwd "")
if(NOT _user STREQUAL "")
	execute_process(COMMAND getent passwd "${_user}"
		OUTPUT_VARIABLE _passwd OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
elseif(DEFINED ENV{PKEXEC_UID} AND NOT "$ENV{PKEXEC_UID}" STREQUAL "0")
	execute_process(COMMAND getent passwd "$ENV{PKEXEC_UID}"
		OUTPUT_VARIABLE _passwd OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()

set(_home "$ENV{HOME}")
if(NOT _user STREQUAL "" OR DEFINED ENV{PKEXEC_UID})
	set(_home "")
	# name:password:uid:gid:gecos:home:shell; read the real home directory
	# instead of assuming /home/<user>.
	if(_passwd MATCHES "^([^:]+):[^:]*:[^:]*:[^:]*:[^:]*:([^:]+):")
		set(_user "${CMAKE_MATCH_1}")
		set(_home "${CMAKE_MATCH_2}")
	endif()
	if(_user STREQUAL "root")
		set(_user "")
	endif()
endif()

set(_desktop_dir "${_home}/Desktop")
if(NOT _home STREQUAL "" AND IS_DIRECTORY "${_desktop_dir}")
	set(_launcher "${_desktop_dir}/Digital Vibrance")
	message(STATUS "Creating Desktop launcher: ${_launcher}")
	file(REMOVE
		"${_desktop_dir}/kwin-saturation-gui.desktop"
		"${_desktop_dir}/KWin Saturation.desktop"
		"${_desktop_dir}/Digital Vibrance.desktop"
		"${_launcher}"
	)
	configure_file("${KWIN_SATURATION_SOURCE_DIR}/kwin-saturation-gui.desktop" "${_launcher}" COPYONLY)
	execute_process(COMMAND chmod 0755 "${_launcher}")
	# Record the launcher so install_manifest.txt lists it for uninstallation.
	list(APPEND CMAKE_INSTALL_MANIFEST_FILES "${_launcher}")

	if(NOT _user STREQUAL "")
		# "user:" assigns the user's login group as well.
		execute_process(COMMAND chown "${_user}:" "${_launcher}" ERROR_QUIET)
		# GNOME-style trust metadata belongs to the user's own metadata store.
		find_program(_runuser runuser)
		if(_runuser)
			execute_process(COMMAND "${_runuser}" -u "${_user}" -- gio set "${_launcher}" metadata::trusted true
				ERROR_QUIET OUTPUT_QUIET)
		endif()
	else()
		execute_process(COMMAND gio set "${_launcher}" metadata::trusted true ERROR_QUIET OUTPUT_QUIET)
	endif()
endif()

# Resolve the icon directory at install time so "cmake --install --prefix" is honoured.
if(IS_ABSOLUTE "${KWIN_SATURATION_ICONDIR}")
	set(_icon_dir "${KWIN_SATURATION_ICONDIR}/hicolor")
else()
	set(_icon_dir "${CMAKE_INSTALL_PREFIX}/${KWIN_SATURATION_ICONDIR}/hicolor")
endif()
execute_process(COMMAND touch "${_icon_dir}" ERROR_QUIET OUTPUT_QUIET)
execute_process(COMMAND gtk-update-icon-cache -q -t -f "${_icon_dir}" ERROR_QUIET OUTPUT_QUIET)
execute_process(COMMAND kbuildsycoca6 --noincremental ERROR_QUIET OUTPUT_QUIET)
