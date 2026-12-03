#!/bin/bash
# Builds SonobusTW for Linux and packages it as dist/SonobusTW-<version>-linux-x86_64.tar.gz
# (the app, an install script, an uninstall script, a desktop icon and a READ ME).
# Run on Linux (GitHub runs it for you: see .github/workflows/linux-build.yml).
# Needs the packages from deb_get_prereqs.sh.
#
# The app is called "sonobustw" so it can sit next to a regular SonoBus install ("sonobus").
set -e
cd "$(dirname "$0")/.."

cmake -DCMAKE_BUILD_TYPE=Release -B build-linux
cmake --build build-linux --target SonoBus_Standalone -j "$(nproc)"

VER="$(cat build-linux/tw-version-string.txt)"          # e.g. 1.7.2-TW157
ARCH="$(uname -m)"                                       # x86_64 on normal PCs
NAME="SonobusTW-${VER}-linux-${ARCH}"
STAGE="dist/${NAME}"
rm -rf "$STAGE"; mkdir -p "$STAGE"

cp build-linux/SonoBus_artefacts/Release/Standalone/sonobus "$STAGE/sonobustw"
strip "$STAGE/sonobustw" || true
cp images/sonobus_logo@2x.png "$STAGE/sonobustw.png"

cat > "$STAGE/sonobustw.desktop" <<'EOF'
[Desktop Entry]
Name=SonobusTW
Comment=SonobusTW - network audio (SonoBus with Leader, Hear in sync and more)
GenericName=Network Audio Streaming Software
Exec=sonobustw %u
Icon=sonobustw
Terminal=false
Type=Application
Categories=AudioVideo;Audio;Network;
EOF

cat > "$STAGE/install.sh" <<'EOF'
#!/bin/bash
# Installs SonobusTW. Run:  sudo ./install.sh
cd "$(dirname "$0")"
PREFIX="${1:-/usr/local}"
install -Dm755 sonobustw         "$PREFIX/bin/sonobustw"         || { echo "Try: sudo $0"; exit 2; }
install -Dm644 sonobustw.desktop "$PREFIX/share/applications/sonobustw.desktop"
install -Dm644 sonobustw.png     "$PREFIX/share/pixmaps/sonobustw.png"
echo "SonobusTW installed. Start it from your apps menu, or type: sonobustw"
EOF

cat > "$STAGE/uninstall.sh" <<'EOF'
#!/bin/bash
# Removes SonobusTW. Run:  sudo ./uninstall.sh   (your settings in ~/.config/sonobus stay)
PREFIX="${1:-/usr/local}"
rm -f "$PREFIX/bin/sonobustw" "$PREFIX/share/applications/sonobustw.desktop" "$PREFIX/share/pixmaps/sonobustw.png"
echo "SonobusTW removed."
EOF
chmod +x "$STAGE/install.sh" "$STAGE/uninstall.sh" "$STAGE/sonobustw"

cat > "$STAGE/READ ME FIRST (Linux).txt" <<EOF
SonobusTW ${VER} for Linux (${ARCH})
====================================

This is SonobusTW: SonoBus with Follow the Leader (FLW Leader), Hear in sync (the ear button),
messages from the Connect page and more. For PCs with Intel/AMD processors (x86_64).
Tested to build on Ubuntu 22.04; it should also run on newer Ubuntu, Debian, Mint, Pop!_OS etc.

1. Install what it needs (Ubuntu/Debian/Mint):
     sudo apt install libopus0 libjack-jackd2-0 libasound2 libcurl4 libfreetype6
   (on newer Ubuntu some names end in "t64", e.g. libasound2t64 - apt tells you)

2. Unpack this folder, open a Terminal in it and run:
     sudo ./install.sh

3. Start "SonobusTW" from your apps menu (or type sonobustw in a Terminal).

You can also run it without installing: double-click sonobustw, or type ./sonobustw in this folder.

It does not replace a regular SonoBus ("sonobus") - both can be installed.
Settings are kept in ~/.config/sonobus/SonobusTW.settings (separate from SonoBus's).

To remove it:  sudo ./uninstall.sh

SonobusTW is free software under the GPL v3, based on SonoBus by Jesse Chappell.
Source code: https://github.com/TimeWarpTW/sonobusTW
EOF

tar -C dist -czf "dist/${NAME}.tar.gz" "$NAME"
echo "Made dist/${NAME}.tar.gz"
