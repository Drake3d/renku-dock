#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Runs after the package is installed: tells the user Dock starts at login
# and how to turn that off, and offers to start it now. The package daemon
# waits for this script, so the message runs in the background.

(
	# When installed with the system, wait for the desktop.
	tries=0
	while ! roster | grep -q -i "x-vnd.Be-TSKB" && [ $tries -lt 300 ]; do
		sleep 1
		tries=$((tries + 1))
	done

	if roster | grep -q -i "x-vnd.Renku-Dock\b"; then
		alert --info "Dock has been updated.

The new version starts the next time you log in." "OK"
		exit 0
	fi

	settings=$(finddir B_USER_SETTINGS_DIRECTORY)
	if [ -e "$settings/Dock - no start at login" ]; then
		login="Dock won't start when you log in: \"Start Dock at login\" is \
turned off in its preferences."
	else
		login="Dock starts when you log in. To change that, open Dock in \
Preferences and turn off \"Start Dock at login\"."
	fi

	alert --info "Dock is installed.

$login" "Not now" "Start Dock"
	if [ $? -eq 1 ]; then
		/system/apps/Dock &
	fi
) > /dev/null 2>&1 &

exit 0
