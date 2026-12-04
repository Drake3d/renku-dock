#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Cross-compiles Dock for RenkuOS x86_64 from a host with a RenkuOS build
# tree. Set RENKU_SOURCE to the tree (default: ../Source).
#
#   ./build.sh            builds objects/Dock and objects/DockPreferences,
#                         and their catalogs in objects/catalogs
#   ./build.sh package    also packages them: objects/renku_dock-*.hpkg
#   ./build.sh catkeys    updates locales/*/en.catkeys from the sources
#   ./build.sh clean

set -e

cd "$(dirname "$0")"
SOURCE=${RENKU_SOURCE:-$(cd ../Source && pwd)}
GEN=$SOURCE/generated.x86_64
PKG=$GEN/objects/haiku/x86_64/packaging/packages_build/regular
DEVELOP=$PKG/hpkg_-haiku_devel.hpkg/contents/develop
HEADERS=$DEVELOP/headers
TOOLS=$GEN/cross-tools-x86_64/bin
HOST_TOOLS=$(ls -d "$GEN"/objects/*/*/release/tools | grep -v /haiku/ | head -1)
CXX=$TOOLS/x86_64-unknown-haiku-g++
OUT=objects

case "$1" in
	clean)
		rm -rf "$OUT"
		exit 0
		;;
	""|package|catkeys)
		;;
	*)
		echo "usage: $0 [clean | package | catkeys]" >&2
		exit 1
		;;
esac

mkdir -p "$OUT/lib"

# The devel package's library links point into an installed system, so
# gather the real libraries in one place for the linker.
for lib in "$PKG"/hpkg_-haiku.hpkg/contents/lib/*.so \
		"$GEN"/build_packages/gcc_syslibs-*/lib/libstdc++.so* \
		"$GEN"/build_packages/gcc_syslibs-*/lib/libgcc_s.so*; do
	ln -sf "$lib" "$OUT/lib/"
done

INCLUDES="-Isrc -Isrc/model -Isrc/preferences -Isrc/views"
INCLUDES="$INCLUDES -I$HEADERS -I$HEADERS/private/interface"
for dir in os os/app os/interface os/kernel os/locale os/storage os/support \
		os/add-ons/tracker os/add-ons/graphics os/drivers; do
	INCLUDES="$INCLUDES -I$HEADERS/$dir"
done
INCLUDES="$INCLUDES -idirafter $HEADERS/posix -idirafter $HEADERS/glibc \
	-idirafter $HEADERS/bsd"

CXXFLAGS="-O2 -Wall -Wno-multichar -Wno-unused -std=gnu++17 -fPIC"

# compile <source>: compiles src/<source>.cpp once, prints its object
compile()
{
	object="$OUT/$(basename $1).o"
	if [ ! -e "$object" ] || [ "src/$1.cpp" -nt "$object" ] \
			|| [ -n "$(find src -name '*.h' -newer "$object" | head -1)" ]; then
		echo "CXX src/$1.cpp" >&2
		$CXX $CXXFLAGS $INCLUDES -c "src/$1.cpp" -o "$object"
	fi
	echo "$object"
}

# link <name> <rdef> <sources...>
link()
{
	name=$1
	rdef=$2
	shift 2
	objects=""
	for source in "$@"; do
		objects="$objects $(compile $source)"
	done

	echo "LINK $name"
	$CXX -o "$OUT/$name" -nostdlib -Wl,--no-undefined -L"$OUT/lib" \
		-L"$DEVELOP/lib" \
		"$DEVELOP/lib/crti.o" "$($CXX -print-file-name=crtbeginS.o)" \
		"$DEVELOP/lib/start_dyn.o" "$DEVELOP/lib/init_term_dyn.o" \
		$objects -lbe -llocalestub -lstdc++ -lgcc_s -lroot \
		"$($CXX -print-file-name=crtendS.o)" "$DEVELOP/lib/crtn.o"

	echo "RC $rdef"
	"$HOST_TOOLS/rc/rc" -o "$OUT/$name.rsrc" "$rdef"
	"$HOST_TOOLS/xres" -o "$OUT/$name" "$OUT/$name.rsrc"
	"$HOST_TOOLS/mimeset" -f --mimedb "$GEN/objects/common/data/mime_db/mime_db" \
		"$OUT/$name"
}

# The translated sources of each program, as in the Jamfile's DoCatalogs
DOCK_CATALOG_SOURCES="model/DockIcons model/DockItem \
	preferences/DockSettingsWindow views/DockView"
PREFERENCES_CATALOG_SOURCES="model/DockIcons preferences/DockSettingsWindow"

# catkeys <program> <signature> <sources...>: writes the English catkeys
# of a program to locales/<program>/en.catkeys
catkeys()
{
	name=$1
	signature=$2
	shift 2
	pre="$OUT/$name.pre"
	: > "$pre"
	for source in "$@"; do
		$CXX $CXXFLAGS $INCLUDES -E -DB_COLLECTING_CATKEYS "src/$source.cpp" \
			>> "$pre"
	done
	mkdir -p "locales/$name"
	echo "CATKEYS locales/$name/en.catkeys"
	"$HOST_TOOLS/locale/collectcatkeys" -w -s "$signature" \
		-o "locales/$name/en.catkeys" "$pre"
	rm -f "$pre"
}

if [ "$1" = catkeys ]; then
	catkeys Dock x-vnd.Renku-Dock $DOCK_CATALOG_SOURCES
	catkeys DockPreferences x-vnd.Renku-DockPreferences \
		$PREFERENCES_CATALOG_SOURCES
	exit 0
fi

# catalogs <program> <signature>: links each locales/<program>/*.catkeys
# into objects/catalogs/<signature>/<language>.catalog
catalogs()
{
	mkdir -p "$OUT/catalogs/$2"
	for keys in locales/$1/*.catkeys; do
		language=$(basename "$keys" .catkeys)
		echo "CATALOG $2/$language.catalog"
		"$HOST_TOOLS/locale/linkcatkeys" -l "$language" -s "$2" \
			-o "$OUT/catalogs/$2/$language.catalog" "$keys"
	done
}

link Dock resources/Dock.rdef \
	DockApp DockWindow preferences/DockSettingsWindow \
	preferences/IconChoiceView model/DockIcons model/DockItem \
	model/DockSettings views/DockView

link DockPreferences resources/DockPreferences.rdef \
	preferences/DockPreferencesApp preferences/DockSettingsWindow \
	preferences/IconChoiceView model/DockIcons model/DockSettings

rm -rf "$OUT/catalogs"
catalogs Dock x-vnd.Renku-Dock
catalogs DockPreferences x-vnd.Renku-DockPreferences

echo "Built $OUT/Dock and $OUT/DockPreferences"

[ "$1" = package ] || exit 0

# The package, laid out as it's installed: Dock in apps, its preference
# panel as "Dock" in preferences and linked into Deskbar's Preferences
# menu, their catalogs, a launch job that starts Dock in each user session,
# and a script that tells the user about it once it's installed.
read VERSION REVISION < packaging/VERSION
STAGE="$OUT/package"
rm -rf "$STAGE"
mkdir -p "$STAGE/apps" "$STAGE/preferences" \
	"$STAGE/data/deskbar/menu/Preferences" "$STAGE/data/user_launch"
cp -p "$OUT/Dock" "$STAGE/apps/Dock"
cp -p "$OUT/DockPreferences" "$STAGE/preferences/Dock"
ln -s ../../../../preferences/Dock "$STAGE/data/deskbar/menu/Preferences/Dock"
cp packaging/dock.launch "$STAGE/data/user_launch/dock"
mkdir -p "$STAGE/data/locale"
cp -R "$OUT/catalogs" "$STAGE/data/locale/catalogs"
mkdir -p "$STAGE/boot/post-install"
cp -p packaging/post-install.sh "$STAGE/boot/post-install/renku_dock.sh"
sed -e "s/@VERSION@/$VERSION/g" -e "s/@REVISION@/$REVISION/g" \
	packaging/renku_dock.PackageInfo > "$STAGE/.PackageInfo"

PACKAGE="$OUT/renku_dock-$VERSION-$REVISION-x86_64.hpkg"
rm -f "$PACKAGE"
echo "PACKAGE $(basename "$PACKAGE")"
"$HOST_TOOLS/package/package" create -C "$STAGE" "$PACKAGE"
echo "Built $PACKAGE"
