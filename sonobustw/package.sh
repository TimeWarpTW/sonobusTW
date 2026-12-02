#!/bin/bash
# Builds SonobusTW for both Apple Silicon and Intel Macs and packages it as
# dist/SonobusTW-<version>.dmg (the app + READ ME FIRST.txt), ready to hand out.
# Usage (from anywhere):  sonobustw/package.sh
set -e
NAME="SonobusTW"
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE/.."
MACOSX_DEPLOYMENT_TARGET=11.0 cmake -DCMAKE_BUILD_TYPE=Release -DUniversalBinary=ON -B build-universal > /dev/null
cmake --build build-universal --target SonoBus_Standalone -j "$(sysctl -n hw.logicalcpu)"

STAGE="dist/stage"
rm -rf "$STAGE"; mkdir -p "$STAGE"
ditto build-universal/SonoBus_artefacts/Release/Standalone/SonobusTW.app "$STAGE/$NAME.app"
codesign --force --deep --sign - "$STAGE/$NAME.app"   # "ad-hoc" signature, no Apple account needed
cp "$HERE/READ ME FIRST.txt" "$STAGE/"

VERSION="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$STAGE/$NAME.app/Contents/Info.plist")"
COMMIT="$(grep SONOBUSTW_COMMIT build-universal/generated/TWVersion.h | cut -d'"' -f2)"
sed -i '' "s|^Build: .*|Build: version $VERSION (commit $COMMIT).|" "$STAGE/READ ME FIRST.txt"

DMG="dist/$NAME-$VERSION.dmg"
rm -f "$DMG"
hdiutil create -volname "$NAME $VERSION" -srcfolder "$STAGE" -ov -format UDZO "$DMG" > /dev/null
echo
echo "Package ready: $(pwd)/$DMG"
