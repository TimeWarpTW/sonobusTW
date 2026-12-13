#!/bin/bash
# Windows test copy packaging (run by the "Windows test copy" recipe on GitHub, after the build).
# Usage: windows-tw/package-test-copy.sh <version> <hours>   (needs EXPIRES_TEXT, EXPIRES_FILE set)
# Makes dist-win/SonobusTWv<version>TM-Windows-expires-<date>.zip and ...-Setup.exe
set -eE
# on any failure: show which line and command failed at the top of the run's page
trap 'echo "::error::package-test-copy.sh line $LINENO failed: $BASH_COMMAND"' ERR

VERSION="$1"
HOURS="${2:-48}"
if [ $((HOURS % 24)) -eq 0 ]; then LENGTH="$((HOURS / 24))-day"; else LENGTH="${HOURS}-hour"; fi
APP="SonobusTWv${VERSION}TM"
OUT="$APP-Windows-expires-$EXPIRES_FILE"
EXE="$(find build-win -name "$APP.exe" -path '*Standalone*' | head -n 1)"
if [ -z "$EXE" ]; then
  echo "::error::$APP.exe not found; exe files in build-win: $(find build-win -name '*.exe' | tr '\n' ' ')"
  exit 1
fi
mkdir -p "dist-win/$OUT"
cp "$EXE" "dist-win/$OUT/$APP.exe"
# TW188: Microsoft Edge's web engine loader (Chart and Lounge Songs pages), next to the program
if [ -n "$TW_WEBVIEW2_DIR" ] && [ -f "$TW_WEBVIEW2_DIR/build/native/x64/WebView2Loader.dll" ]; then
  cp "$TW_WEBVIEW2_DIR/build/native/x64/WebView2Loader.dll" "dist-win/$OUT/"
else
  echo "::warning::WebView2Loader.dll not added: web pages will use the old Internet Explorer engine"
fi

cat > "dist-win/$OUT/READ ME FIRST.txt" <<TXT
$APP - $LENGTH test copy for Windows
==================================

This is a test copy of SonobusTW (a modified SonoBus, version 1.7.2-TW$VERSION).
It stops working on $EXPIRES_TEXT (UTC - check your own time zone).
After that it won't open any more. If it's open then, it warns you 10 minutes
before and closes at that time.

It's a separate program with its own settings: it doesn't change your regular
SonoBus or SonobusTW.

INSTALLING
1. Double-click $OUT-Setup.exe.
   Windows may say "Windows protected your PC": click "More info",
   then "Run anyway". It installs into Program Files and lets the
   program through Windows Firewall (it needs that for network audio).
   (Or use the ZIP: unzip it anywhere and double-click $APP.exe.)
2. Use headphones.
3. In the app's Setup Audio, set the device type to ASIO and pick
   your audio interface's ASIO driver (lowest delay). No ASIO driver?
   Use "Windows Audio (Exclusive Mode)" with a 128 or 256 buffer,
   or install ASIO4ALL (asio4all.org).

It connects with regular SonoBus and SonobusTW users as normal.
Uninstall: Windows Settings > Apps > $APP.
TXT

(cd dist-win && 7z a -tzip "$OUT.zip" "$OUT" > /dev/null)

ISCC="/c/Program Files (x86)/Inno Setup 6/ISCC.exe"
if [ ! -f "$ISCC" ]; then choco install innosetup -y --no-progress > /dev/null; fi
ICON="$(find build-win -name icon.ico | head -n 1)"
ARGS=("/DAppName=$APP" "/DOutName=$OUT-Setup" "/DAppVersion=$(cat build-win/tw-version-string.txt)"
      "/DSourceDir=$(cygpath -w "$PWD/dist-win/$OUT")" "/DOutDir=$(cygpath -w "$PWD/dist-win")")
[ -n "$ICON" ] && ARGS+=("/DIconFile=$(cygpath -w "$PWD/$ICON")")
# MSYS_NO_PATHCONV: stops Git Bash turning the /D... settings into file paths
if ! MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL="*" "$ISCC" "${ARGS[@]}" "$(cygpath -w "$PWD/windows-tw/SonobusTW.iss")" > iscc.log 2>&1; then
  grep -v "^\s*$" iscc.log | tail -n 8 | while IFS= read -r l; do echo "::error::Inno Setup: $l"; done
  exit 1
fi
ls -la dist-win
echo "OUT=$OUT" >> "$GITHUB_ENV"
