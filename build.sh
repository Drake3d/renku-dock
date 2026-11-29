#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Cross-compiles Dock for RenkuOS x86_64 from a host with a RenkuOS build
# tree. Set RENKU_SOURCE to the tree (default: ../Source).
#
#   ./build.sh            builds objects/Dock and objects/DockPreferences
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

if [ "$1" = clean ]; then
	rm -rf "$OUT"
	exit 0
fi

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
	"$HOST_TOOLS/mimeset" -f "$OUT/$name" 2>/dev/null || true
}

link Dock resources/Dock.rdef \
	DockApp DockWindow preferences/DockSettingsWindow \
	preferences/IconChoiceView model/DockIcons model/DockItem \
	model/DockSettings views/DockView

link DockPreferences resources/DockPreferences.rdef \
	preferences/DockPreferencesApp preferences/DockSettingsWindow \
	preferences/IconChoiceView model/DockIcons model/DockSettings

echo "Built $OUT/Dock and $OUT/DockPreferences"
