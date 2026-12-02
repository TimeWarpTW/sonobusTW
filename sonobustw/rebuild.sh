#!/bin/bash
# Rebuilds the SonobusTW app for this Mac (quick, Apple Silicon or Intel - whichever this Mac is)
# and optionally opens it. Run from anywhere:
#   sonobustw/rebuild.sh         build only
#   sonobustw/rebuild.sh open    build, then open the app
set -e
cd "$(dirname "$0")/.."
# MACOSX_DEPLOYMENT_TARGET works around an old-JUCE vs new-macOS-SDK error.
MACOSX_DEPLOYMENT_TARGET=11.0 cmake -DCMAKE_BUILD_TYPE=Release -DUniversalBinary=OFF -B build > /dev/null
cmake --build build --target SonoBus_Standalone -j "$(sysctl -n hw.logicalcpu)"
APP="build/SonoBus_artefacts/Release/Standalone/SonobusTW.app"
echo
echo "Built: $(pwd)/$APP"
if [ "$1" = "open" ]; then open "$APP"; fi
