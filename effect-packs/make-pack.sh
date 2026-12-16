#!/bin/sh
# Makes the .zip of an effect pack.
#
#   cd effect-packs/my-pack
#   ../make-pack.sh            -> my-pack-1.0.zip   (source: Photeko compiles it)
#   ../make-pack.sh --compiled -> my-pack-1.0-linux-x86_64.zip (also the .so)
#
# The compiled zip also needs: gcc, pkg-config and the cairo and GLib
# development files (Debian/Ubuntu: build-essential pkg-config libcairo2-dev
# libglib2.0-dev).
set -e
[ -f pack.ini ] || { echo "Run this script in the folder of a pack (with pack.ini)."; exit 1; }
id=$(sed -n 's/^id=//p' pack.ini | head -n1)
ver=$(sed -n 's/^version=//p' pack.ini | head -n1)
[ -n "$id" ] || { echo "pack.ini has no id"; exit 1; }
if [ ! -f include/photeko-pack.h ] && [ -f ../template/include/photeko-pack.h ]; then
	mkdir -p include && cp ../template/include/photeko-pack.h include/
fi
out="$id-$ver"
files="pack.ini src include"
[ -d pixmaps ] && files="$files pixmaps"
[ -f README.md ] && files="$files README.md"
if [ "$1" = "--compiled" ]; then
	mkdir -p lib
	cc -shared -fPIC -O2 -Wall -Iinclude -o "lib/$id.so" src/*.c \
		$(pkg-config --cflags --libs cairo glib-2.0 gmodule-2.0) -lm
	files="$files lib"
	out="$out-linux-$(uname -m)"
fi
rm -f "../$out.zip"
zip -qr "../$out.zip" $files
echo "Made ../$out.zip"
