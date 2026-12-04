#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Installs Dock for the current user on RenkuOS:
#   - Dock in ~/config/non-packaged/apps, started at every login unless
#     "Start Dock at login" is turned off in its preferences
#   - its preference panel as "Dock" in Deskbar's Preferences menu
#   - the catalogs of both, from the catkeys in locales/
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

CATALOGS=$NONPACKAGED/data/locale/catalogs

mkdir -p "$NONPACKAGED/apps" "$NONPACKAGED/preferences" \
	"$NONPACKAGED/data/deskbar/menu/Preferences" "$NONPACKAGED/data/launch"

copyattr -d "$DOCK" "$NONPACKAGED/apps/Dock"
copyattr -d "$PREFERENCES" "$NONPACKAGED/preferences/Dock"

# Each program finds its catalogs in a folder named after its signature,
# without the "application/".
for program in Dock:x-vnd.Renku-Dock \
		DockPreferences:x-vnd.Renku-DockPreferences; do
	name=${program%%:*}
	signature=${program#*:}
	mkdir -p "$CATALOGS/$signature"
	for keys in locales/$name/*.catkeys; do
		language=$(basename "$keys" .catkeys)
		linkcatkeys -l "$language" -s "$signature" \
			-o "$CATALOGS/$signature/$language.catalog" "$keys"
	done
done

# Deskbar's Preferences menu lists the links in this folder.
ln -sf "$NONPACKAGED/preferences/Dock" \
	"$NONPACKAGED/data/deskbar/menu/Preferences/Dock"

# A launch job starts Dock at every login, like the package's, and skips
# it while the preferences have turned that off.
sed -e "s#/system/apps/Dock#$NONPACKAGED/apps/Dock#" \
	-e "s#Installed as data/user_launch/dock by the package.#Installed by install.sh.#" \
	packaging/dock.launch > "$NONPACKAGED/data/launch/dock"
# replaces the link earlier versions put in boot/launch
rm -f "$SETTINGS/boot/launch/Dock"

echo "Installed. Start Dock now with: $NONPACKAGED/apps/Dock &"
