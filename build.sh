#!/bin/sh
# Build and install winebridge-zwo-asicamera2 (Wine builtin ASICamera2.dll -> ZWO Linux SDK).
#   SDK=/path/to/ASI_linux_mac_SDK_V1.xx ./build.sh
# Installs to ~/.local/lib/winebridge-zwo-asicamera2/x86_64-unix/ (use that folder's parent as WINEDLLPATH).
#
# ASILIB= picks the libASICamera2.so the bridge forwards to (default: ZWO's, in vendor/). For another library with
# ZWO's Linux API, give it and another DEST:
#   ASILIB=/path/to/other/libASICamera2.so DEST=$HOME/.local/lib/winebridge-zwo-asicamera2-other ./build.sh
set -eu
cd "$(dirname "$0")"
WINETOOLS="${WINETOOLS:-$HOME/.local/opt/winedev/usr/lib/x86_64-linux-gnu/wine}"
[ -x /usr/bin/winegcc ] && [ -z "${WINETOOLS_FORCE:-}" ] && WINETOOLS=/usr/lib/x86_64-linux-gnu/wine
DEST="${DEST:-$HOME/.local/lib/winebridge-zwo-asicamera2}"
ASILIB="${ASILIB:-vendor/libASICamera2.so}"

if [ -n "${SDK:-}" ]; then
    mkdir -p vendor
    cp "$SDK/include/ASICamera2.h" vendor/
    cp "$SDK/lib/x64/libASICamera2.so."* vendor/libASICamera2.so
    cp "$SDK/license.txt" vendor/ZWO-license.txt
fi
[ -f vendor/ASICamera2.h ] || { echo "Set SDK= to the ZWO Linux SDK folder on first build" >&2; exit 1; }
[ -f "$ASILIB" ] || { echo "No libASICamera2.so at $ASILIB" >&2; exit 1; }

mkdir -p build
"$WINETOOLS/winegcc" -shared -O2 -Wall -Wno-attributes -L"$WINETOOLS/x86_64-unix" \
    -Ivendor -o build/ASICamera2.dll.so ASICamera2.spec asi_bridge.c \
    -L"$(dirname "$ASILIB")" -lASICamera2 -Wl,-rpath,'$ORIGIN'
# Placeholder PE file: put it where the Windows program looks for ASICamera2.dll.
"$WINETOOLS/winebuild" --dll --fake-module -m64 -E ASICamera2.spec -F ASICamera2.dll -o build/ASICamera2.dll

mkdir -p "$DEST/x86_64-unix"
cp build/ASICamera2.dll.so "$DEST/x86_64-unix/asicamera2.dll.so"  # Wine looks up builtins in lower case
cp "$ASILIB" "$DEST/x86_64-unix/libASICamera2.so"
cp build/ASICamera2.dll vendor/ZWO-license.txt "$DEST/"
echo "Installed to $DEST (WINEDLLPATH=$DEST)"
