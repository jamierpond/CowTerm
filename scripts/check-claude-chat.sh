#!/bin/sh
# Shows the Claude session list and a live chat in the development build,
# against the real claude-agent-host, without anyone pressing keys:
#   1. opens the development app as its own instance (COWTERM_INSTANCE, its own
#      config copy, store and daemon; never the installed CowTerm) with the
#      session list up (COWTERM_OPEN_ON_LAUNCH=claude-sessions);
#   2. starts claude (haiku) in that instance's one pane, through its own
#      daemon, and asks it to run a command, so it stops on a permission prompt;
#   3. screenshots the list, where that session is marked as in a pane;
#   4. reopens the app with the chat of the active pane up and screenshots it;
#   5. renders the same list and chat off screen, with the instance's daemon
#      saying what its pane runs, for when the screen cannot be captured (a
#      locked or sleeping Mac);
#   6. ends claude, the instance's pane, its daemon and the app.
# Pictures go to build/renders/claude-chat-app/. Costs a cent of haiku.
#
# usage: scripts/check-claude-chat.sh [build directory]
set -u

build_dir="${1:-build}"
app="$build_dir/Terminal/CowTerm.app"
executable="$(cd "$app/Contents/MacOS" && pwd)/CowTerm"
instance="claude-chat-check"
config_copy="$HOME/.config/cowterm.$instance.json"
output="$build_dir/renders/claude-chat-app"
claude_folder="$HOME/projects/CowTerm"
seconds_for_app=8
seconds_for_claude=25
seconds_for_list_refresh=12
seconds_for_chat=10

export COWTERM_INSTANCE="$instance"
mkdir -p "$output"
cp "$HOME/.config/cowterm.json" "$config_copy"

open_app() {
    scripts/open-cowterm-cleanly.sh "$app" -n --env COWTERM_INSTANCE="$instance" --env COWTERM_OPEN_ON_LAUNCH="$1"
    sleep "$seconds_for_app"
}

quit_app() {
    pkill -TERM -f "^$executable\$" || true
    sleep 2
}

# The development window's title ends in its build's commit, which the
# installed CowTerm's does not share.
capture() {
    screencap --window "+$(git rev-parse --short HEAD)" --out "$output/$1.png" && echo "screenshot: $output/$1.png"
}

open_app claude-sessions
# claude takes a while to start, and an Enter written with the prompt would be
# part of a paste, so the prompt and its Enter go separately.
scripts/type-into-instance-pane.py "$executable" \
    "cd '$claude_folder' && claude --model haiku --permission-mode default\\r" --pause 1
sleep "$seconds_for_claude"
scripts/type-into-instance-pane.py "$executable" \
    "Run this shell command and nothing else: touch /tmp/cowterm-claude-chat-check-probe" "\\r" --pause 1
sleep "$seconds_for_list_refresh"
capture list-in-app
quit_app

open_app claude-chat-of-active-pane
sleep "$seconds_for_chat"
capture chat-in-app
quit_app

"$build_dir/Tests/CowTermRenderClaudeChat" "$output" --in-a-pane

scripts/type-into-instance-pane.py "$executable" --stop-instance
rm -f "$config_copy"
rm -rf "$HOME/Library/Application Support/pond/CowTerm/sessions-$instance"
