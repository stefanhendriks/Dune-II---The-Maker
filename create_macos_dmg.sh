#!/bin/bash
# Wraps dist/D2TM.app (see create_macos_bundle.sh) into a drag-to-install DMG.
# Usage: ./create_macos_dmg.sh [output.dmg]   (default: dist/D2TM.dmg)
set -euo pipefail

APP="dist/D2TM.app"
DMG="${1:-dist/D2TM.dmg}"

if [ ! -d "$APP" ]; then
    echo "$APP not found: run ./create_macos_bundle.sh first" >&2
    exit 1
fi

STAGING=$(mktemp -d)
trap 'rm -rf "$STAGING"' EXIT

cp -pR "$APP" "$STAGING/"
ln -s /Applications "$STAGING/Applications"

mkdir -p "$(dirname "$DMG")"
rm -f "$DMG"
hdiutil create -volname D2TM -srcfolder "$STAGING" -ov -format UDZO "$DMG"
echo "Done: $DMG"
