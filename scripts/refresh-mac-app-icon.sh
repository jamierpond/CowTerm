#!/bin/sh
# Makes the Dock and Finder show the installed CowTerm.app's current icon
# instead of the one macOS cached for an earlier build: touches the bundle,
# re-registers it with Launch Services, deletes this user's Dock and icon
# service caches (none of which needs sudo) and restarts the Dock.
#
#   scripts/refresh-mac-app-icon.sh [app bundle]
set -eu
app="${1:-$HOME/.local/libexec/cowterm/CowTerm.app}"
lsregister="/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister"
user_cache_folder=$(getconf DARWIN_USER_CACHE_DIR)

touch "$app" "$app/Contents/Info.plist"
"$lsregister" -f "$app"
rm -rf "$user_cache_folder/com.apple.dock.iconcache" "$user_cache_folder/com.apple.iconservices"
# The icon agent keeps drawn icons in memory, so deleting its files alone leaves the old one showing.
killall iconservicesagent 2>/dev/null || true
killall Dock
echo "Refreshed the icon of $app"
