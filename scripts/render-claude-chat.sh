#!/bin/sh
# Renders the Claude session list and one session's chat off screen to PNGs at
# ultrawide, default, tall narrow and phone portrait window shapes, from the
# real claude-agent-host on this Mac and every searchDirs host (a host without
# it shows as not available), then writes protanopia, deuteranopia and
# greyscale views of each. Runs in an isolated instance; nothing is typed into
# any session. The instance gets a copy of your cowterm.json, so the machine
# names and searchDirs hosts are yours.
# usage: scripts/render-claude-chat.sh [output folder] [session uri]
set -e

build_directory="${BUILD_DIRECTORY:-build}"
output_directory="${1:-$build_directory/renders/claude-chat}"

instance="render-claude-chat"
config_copy="$HOME/.config/cowterm.$instance.json"

mkdir -p "$output_directory"
cp "$HOME/.config/cowterm.json" "$config_copy"
rm -f "$output_directory"/*.png
COWTERM_INSTANCE="$instance" "$build_directory/Tests/CowTermRenderClaudeChat" "$output_directory" ${2:+"$2"} || status=$?
rm -f "$config_copy"

for picture in "$output_directory"/list-*.png "$output_directory"/chat-*.png; do
    [ -f "$picture" ] && scripts/simulate-colour-vision.py "$picture"
done

exit "${status:-0}"
