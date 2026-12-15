#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
app="$HOME/Applications/Hot Wheels - Stunt Track Driver.app"
data="$HOME/Library/Application Support/StuntTrackDriver"
for d in DATA MENUDATA SAVES; do
    test -d "$data/$d" || { echo "Missing $data/$d" >&2; exit 1; }
done
gmake mac SDL_CFLAGS="$(sdl2-config --cflags)" SDL_LIBS="$(sdl2-config --libs)"
mkdir -p "$app/Contents/MacOS"
cp build/mac/stunt "$app/Contents/MacOS/stunt.new"
mv -f "$app/Contents/MacOS/stunt.new" "$app/Contents/MacOS/stunt"
cat > "$app/Contents/MacOS/Launch" <<'SH'
#!/bin/sh
exec "$(dirname "$0")/stunt" "$HOME/Library/Application Support/StuntTrackDriver"
SH
chmod +x "$app/Contents/MacOS/Launch"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Launch</string>
<key>CFBundleIdentifier</key><string>org.stunttrackdriver.mac</string>
<key>CFBundleName</key><string>Stunt Track Driver</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
plutil -lint "$app/Contents/Info.plist"
