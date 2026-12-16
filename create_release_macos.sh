#!/bin/bash
set -euo pipefail

# Package bin/ (built and filled by ./create_release.sh) as a macOS D2TM.app,
# plus a zip and a drag-to-install DMG, into dist/.
# Usage: ./create_release_macos.sh [--link]  (--link: symlink /Applications/D2TM.app to dist/D2TM.app)
# ponytail: the binary links homebrew SDL3 dynamically, so the .app runs on machines
# with homebrew SDL3; a fully self-contained bundle (copy the dylibs into
# Contents/Frameworks and fix them up with install_name_tool) is a follow-up,
# see upstream issue #2029.

case "${1:-}" in
  "" | --link) ;;
  *) echo "usage: $0 [--link]" >&2; exit 1 ;;
esac

if [[ "$(uname)" != "Darwin" ]]; then
  echo "This script produces macOS artifacts; run it on a Mac." >&2
  exit 1
fi

if [[ ! -x bin/d2tm ]]; then
  echo "bin/d2tm not found - run ./create_release.sh first." >&2
  exit 1
fi

# never pull the files away from under a running game: with its working directory deleted every
# later file load fails (the win screen crashed on its missing scene that way)
if lsof -a -c d2tm -d cwd 2>/dev/null | grep -q "$PWD/dist/D2TM.app"; then
  echo "D2TM is running from dist/D2TM.app - quit it before rebuilding." >&2
  exit 1
fi

# --link replaces only a (possibly stale) link, never an installed copy of the game
LINK=/Applications/D2TM.app
if [[ "${1:-}" == "--link" && -e "$LINK" && ! -L "$LINK" ]]; then
  echo "$LINK exists and is not a symlink - move it away first if you want the link instead." >&2
  exit 1
fi

SHORT_SHA=$(git rev-parse --short HEAD)
APP="dist/D2TM.app"

rm -rf dist
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

echo "1. Copying the bin/ payload into the bundle"
cp -R bin "$APP/Contents/Resources/bin"

echo "2. Writing the launcher (keeps data loading relative to the payload)"
cat > "$APP/Contents/MacOS/D2TM" <<'EOF'
#!/bin/bash
cd "$(dirname "$0")/../Resources/bin" || exit 1
exec ./d2tm "$@"
EOF
chmod +x "$APP/Contents/MacOS/D2TM"

echo "3. Writing Info.plist"
cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>               <string>D2TM</string>
    <key>CFBundleDisplayName</key>        <string>Dune II - The Maker</string>
    <key>CFBundleExecutable</key>         <string>D2TM</string>
    <key>CFBundleIdentifier</key>         <string>com.d2tm.game</string>
    <key>CFBundlePackageType</key>        <string>APPL</string>
    <key>CFBundleShortVersionString</key> <string>$SHORT_SHA</string>
    <key>CFBundleIconFile</key>           <string>D2TM</string>
    <key>LSMinimumSystemVersion</key>     <string>12.0</string>
    <key>NSHighResolutionCapable</key>    <true/>
</dict>
</plist>
EOF

echo "4. Building the icon from d2tm.ico (best effort)"
TMPICON="$(mktemp -d)"
ICONSET="$TMPICON/D2TM.iconset"
mkdir -p "$ICONSET"
MASTER=""
if sips -s format png d2tm.ico --out "$TMPICON/icon.png" >/dev/null 2>&1; then
  if command -v ffmpeg >/dev/null 2>&1; then
    # d2tm.ico stores alpha in 4 bits and sips copies it without rescaling: "opaque" arrives as
    # 15/255 and the system draws a near-invisible ghost. alpha*17 restores it. The pixel art is
    # then upscaled nearest-neighbor on a dark base, for contrast with the yellow soldier.
    ffmpeg -loglevel error -y -i "$TMPICON/icon.png" -filter_complex \
      "[0:v]geq=r='r(X,Y)':g='g(X,Y)':b='b(X,Y)':a='alpha(X,Y)*17',format=rgba[s];color=c=0x15152B:s=1024x1024:d=1[bg];[s]scale=704:704:flags=neighbor[f];[bg][f]overlay=160:160" \
      -frames:v 1 "$TMPICON/master.png" && MASTER="$TMPICON/master.png"
    # guard: a ghosted soldier never gets bright; catch it here, not in Spotlight
    ffmpeg -loglevel error -i "$TMPICON/master.png" -vf "signalstats,metadata=print:file=-" -f null - 2>/dev/null \
      | awk -F= '/lavfi.signalstats.YMAX/ { if ($2 < 150) exit 1 }' \
      || echo "   WARNING: the icon came out dark, the soldier is probably ghosted" >&2
  else
    echo "   WARNING: ffmpeg not found, the icon cannot be built; bundling without an icon" >&2
  fi
else
  echo "   WARNING: sips could not read d2tm.ico; bundling without an icon" >&2
fi
if [[ -n "$MASTER" ]]; then
  # small sizes read better smoothed than aliased, so they are downscaled from the master
  for size in 16 32 128 256 512; do
    sips -z "$size" "$size" "$MASTER" --out "$ICONSET/icon_${size}x${size}.png" >/dev/null
    sips -z $((size*2)) $((size*2)) "$MASTER" --out "$ICONSET/icon_${size}x${size}@2x.png" >/dev/null
  done
  if iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/D2TM.icns" 2>/dev/null; then
    echo "   icon: D2TM.icns"
  else
    echo "   WARNING: iconutil failed; bundling without an icon" >&2
  fi
fi
rm -rf "$TMPICON"

echo "5. Zipping the app"
(cd dist && zip -qyr "D2TM-macos-$SHORT_SHA.zip" D2TM.app)

echo "6. Building the drag-to-install DMG"
STAGE="$(mktemp -d)"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
hdiutil create -volname "D2TM" -srcfolder "$STAGE" -ov -format UDZO "dist/D2TM-macos-$SHORT_SHA.dmg" >/dev/null
rm -rf "$STAGE"

echo "7. Asking Spotlight to index the bundle"
# left alone, Spotlight takes minutes to pick up a rebuilt bundle, so D2TM drops out of its
# results for a while after every rebuild
mdimport "$PWD/$APP" || echo "   WARNING: mdimport failed; Spotlight will index the bundle later" >&2

if [[ "${1:-}" == "--link" ]]; then
  echo "8. Linking /Applications/D2TM.app to the packaged build"
  ln -sfn "$PWD/$APP" "$LINK"
fi

echo "Done. Artifacts in dist/:"
ls -lh dist | grep -v "^total\|^d.*D2TM.app"
