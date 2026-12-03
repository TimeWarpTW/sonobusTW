#!/bin/bash
# Builds SonobusTW for Linux and packages it as a .tar.gz in dist/
# (the app, an install script, an uninstall script, a desktop icon and a READ ME).
# Run on Linux (GitHub runs it for you: see .github/workflows/ on the fork's main branch).
# Needs the packages from deb_get_prereqs.sh.
#
#   linux/package-linux.sh                    regular copy: "sonobustw"
#   linux/package-linux.sh <hours> <version>  test copy that stops working <hours> after this runs,
#                                             e.g. 48 158 makes "SonobusTWv158TM" ("sonobustwv158tm")
#
# The app has its own name so it can sit next to a regular SonoBus install ("sonobus").
set -e
cd "$(dirname "$0")/.."

HOURS="$1"
TRIAL_OF="$2"
CMAKE_EXTRA=""
if [ -n "$HOURS" ]; then
  EXPIRES=$(( $(date +%s) + HOURS * 3600 ))
  EXPIRES_TEXT="$(date -u -d "@$EXPIRES" '+%a %b %d %Y, %H:%M UTC')"
  EXPIRES_FILE="$(date -u -d "@$EXPIRES" '+%Y-%m-%d-%H%M')"
  CMAKE_EXTRA="-DTW_EXPIRES_AT=$EXPIRES -DTW_TRIAL_OF=$TRIAL_OF"
  echo "Test copy expires: $EXPIRES_TEXT"
fi

cmake -DCMAKE_BUILD_TYPE=Release $CMAKE_EXTRA -B build-linux
cmake --build build-linux --target SonoBus_Standalone -j "$(nproc)"

VER="$(cat build-linux/tw-version-string.txt)"          # e.g. 1.7.2-TW158 (or 1.7.2-TW158-TM)
ARCH="$(uname -m)"                                       # x86_64 on normal PCs
APPNAME="SonobusTW"
if [ -n "$HOURS" ]; then APPNAME="SonobusTWv${TRIAL_OF}TM"; fi
BIN="$(echo "$APPNAME" | tr 'A-Z' 'a-z')"                # sonobustw / sonobustwv158tm
NAME="${APPNAME}-${VER}-linux-${ARCH}"
if [ -n "$HOURS" ]; then NAME="${APPNAME}-linux-${ARCH}-expires-${EXPIRES_FILE}"; fi
STAGE="dist/${NAME}"
rm -rf "$STAGE"; mkdir -p "$STAGE"

cp build-linux/SonoBus_artefacts/Release/Standalone/sonobus "$STAGE/${BIN}"
strip "$STAGE/${BIN}" || true
cp images/sonobus_logo@2x.png "$STAGE/${BIN}.png"

cat > "$STAGE/${BIN}.desktop" <<EOF
[Desktop Entry]
Name=${APPNAME}
Comment=${APPNAME} - network audio (SonoBus with Leader, Hear in sync and more)
GenericName=Network Audio Streaming Software
Exec=${BIN} %u
Icon=${BIN}
Terminal=false
Type=Application
Categories=AudioVideo;Audio;Network;
EOF

cat > "$STAGE/install.sh" <<EOF
#!/bin/bash
# Installs ${APPNAME}. Run:  sudo ./install.sh
cd "\$(dirname "\$0")"
PREFIX="\${1:-/usr/local}"
install -Dm755 ${BIN}         "\$PREFIX/bin/${BIN}"         || { echo "Try: sudo \$0"; exit 2; }
install -Dm644 ${BIN}.desktop "\$PREFIX/share/applications/${BIN}.desktop"
install -Dm644 ${BIN}.png     "\$PREFIX/share/pixmaps/${BIN}.png"
echo "${APPNAME} installed. Start it from your apps menu, or type: ${BIN}"
EOF

cat > "$STAGE/uninstall.sh" <<EOF
#!/bin/bash
# Removes ${APPNAME}. Run:  sudo ./uninstall.sh   (its settings in ~/.config/sonobus stay)
PREFIX="\${1:-/usr/local}"
rm -f "\$PREFIX/bin/${BIN}" "\$PREFIX/share/applications/${BIN}.desktop" "\$PREFIX/share/pixmaps/${BIN}.png"
echo "${APPNAME} removed."
EOF
chmod +x "$STAGE/install.sh" "$STAGE/uninstall.sh" "$STAGE/${BIN}"

if [ -n "$HOURS" ]; then
  TITLE="${APPNAME} for Linux (${ARCH}) - ${HOURS}-hour test copy"
  EXPIRY="This is a test copy of SonobusTW TW${TRIAL_OF}. It stops working on ${EXPIRES_TEXT}
(UTC = London winter time; by your computer's clock). After that it won't open any more.
If it's open then, it warns you 10 minutes before and closes at that time.
"
else
  TITLE="SonobusTW ${VER} for Linux (${ARCH})"
  EXPIRY=""
fi

cat > "$STAGE/READ ME FIRST (Linux).txt" <<EOF
${TITLE}
====================================

${EXPIRY}
This is SonobusTW: SonoBus with Follow the Leader (FLW Leader), Hear in sync (the ear button),
messages from the Connect page and more. For PCs with Intel/AMD processors (x86_64).
Built on Ubuntu 22.04; it should also run on newer Ubuntu, Debian, Mint, Pop!_OS etc.

1. Install what it needs (Ubuntu/Debian/Mint):
     sudo apt install libopus0 libjack-jackd2-0 libasound2 libcurl4 libfreetype6
   (on newer Ubuntu some names end in "t64", e.g. libasound2t64 - apt tells you)
   Only for the Lounge Songs window (everything else works without it), if your Linux has it:
     sudo apt install libwebkit2gtk-4.0-dev

2. Unpack this folder, open a Terminal in it and run:
     sudo ./install.sh

3. Start "${APPNAME}" from your apps menu (or type ${BIN} in a Terminal).

You can also run it without installing: type ./${BIN} in a Terminal in this folder.

It does not replace a regular SonoBus ("sonobus") - both can be installed.
Settings are kept in ~/.config/sonobus/${APPNAME}.settings (separate from SonoBus's).
Use headphones.

To remove it:  sudo ./uninstall.sh

SonobusTW is free software under the GPL v3, based on SonoBus by Jesse Chappell.
Source code: https://github.com/TimeWarpTW/sonobusTW
EOF

tar -C dist -czf "dist/${NAME}.tar.gz" "$NAME"
echo "Made dist/${NAME}.tar.gz"
