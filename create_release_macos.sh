#!/bin/bash
# Wraps the packaged ./bin payload (see create_release.sh) into dist/D2TM.app.
# Usage: ./create_release_macos.sh [git-sha]
set -euo pipefail

VERSION="0.0.0"   # CFBundleVersion must be dotted numbers
GIT_SHA="${1:-unknown}"
APP="dist/D2TM.app"

if [ ! -x bin/d2tm ]; then
    echo "bin/d2tm not found: run ./create_release.sh first" >&2
    exit 1
fi

echo "Creating $APP (build $GIT_SHA)"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp -pR bin "$APP/Contents/Resources/bin"

# The game resolves settings.ini, data/ and mods/ relative to the working
# directory, so the launcher must cd into the payload before starting it.
cat > "$APP/Contents/MacOS/D2TM" <<'LAUNCHER'
#!/bin/bash
cd "$(dirname "$0")/../Resources/bin" || exit 1
exec ./d2tm "$@"
LAUNCHER
chmod +x "$APP/Contents/MacOS/D2TM"

cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>D2TM</string>
    <key>CFBundleDisplayName</key>
    <string>Dune II - The Maker</string>
    <key>CFBundleIdentifier</key>
    <string>com.fundynamic.d2tm</string>
    <key>CFBundleExecutable</key>
    <string>D2TM</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleVersion</key>
    <string>$VERSION</string>
    <key>CFBundleShortVersionString</key>
    <string>$VERSION</string>
    <key>D2TMGitSha</key>
    <string>$GIT_SHA</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.games</string>
</dict>
</plist>
PLIST

echo "Done: $APP"
