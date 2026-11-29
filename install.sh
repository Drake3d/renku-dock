#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Installs Dock for the current user on RenkuOS:
#   - Dock in ~/config/non-packaged/apps, started at every login
#   - its preference panel as "Dock" in Deskbar's Preferences menu
#
# Builds with the makefile-engine first unless given prebuilt binaries:
#   ./install.sh [Dock DockPreferences]

set -e
cd "$(dirname "$0")"

if [ $# -eq 2 ]; then
	DOCK=$1
	PREFERENCES=$2
else
	make
	make -f Makefile.preferences
	DOCK=$(ls -d objects.*-release/Dock | head -1)
	PREFERENCES=$(ls -d objects.*-release/DockPreferences | head -1)
fi

NONPACKAGED=$(finddir B_USER_NONPACKAGED_DIRECTORY)
SETTINGS=$(finddir B_USER_SETTINGS_DIRECTORY)

mkdir -p "$NONPACKAGED/apps" "$NONPACKAGED/preferences" \
	"$NONPACKAGED/data/deskbar/menu/Preferences" "$SETTINGS/boot/launch"

copyattr -d "$DOCK" "$NONPACKAGED/apps/Dock"
copyattr -d "$PREFERENCES" "$NONPACKAGED/preferences/Dock"

# Deskbar's Preferences menu lists the links in this folder.
ln -sf "$NONPACKAGED/preferences/Dock" \
	"$NONPACKAGED/data/deskbar/menu/Preferences/Dock"

# Links in boot/launch are opened at every login.
ln -sf "$NONPACKAGED/apps/Dock" "$SETTINGS/boot/launch/Dock"

echo "Installed. Start Dock now with: $NONPACKAGED/apps/Dock &"
