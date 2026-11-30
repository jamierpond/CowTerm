#!/bin/sh
# Writes the iPhone app's icons, in every size iOS asks an iPhone app for,
# from the logo's full-bleed square icon (Art/Logo/CowTermIcon-square.svg,
# made by `just logo`): iOS wants opaque squares and rounds the corners
# itself. Each size is drawn from the vector file, not scaled from a bitmap.
#
#   scripts/make-ios-app-icon.sh
set -eu
cd "$(dirname "$0")/.."
icon_set="iOS/Resources/Assets.xcassets/AppIcon.appiconset"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
square_icon="Art/Logo/CowTermIcon-square.svg"

# point size, scale, idiom: the iPhone home screen, Spotlight, Settings and
# notifications at 2x and 3x, and the App Store's 1024.
sizes="20 2 iphone
20 3 iphone
29 2 iphone
29 3 iphone
40 2 iphone
40 3 iphone
60 2 iphone
60 3 iphone
1024 1 ios-marketing"

echo "$sizes" | while read -r points scale idiom; do
    pixels=$((points * scale))
    file="AppIcon-${points}@${scale}x.png"
    rsvg-convert --width "$pixels" --height "$pixels" "$square_icon" \
        | magick - -alpha off -strip "PNG24:$icon_set/$file"
    printf '    {"filename": "%s", "idiom": "%s", "scale": "%sx", "size": "%sx%s"},\n' \
        "$file" "$idiom" "$scale" "$points" "$points"
done > "$work/images"

{
    echo '{'
    echo '  "images": ['
    sed '$ s/,$//' "$work/images"
    echo '  ],'
    echo '  "info": {"author": "xcode", "version": 1}'
    echo '}'
} > "$icon_set/Contents.json"
ls "$icon_set"
