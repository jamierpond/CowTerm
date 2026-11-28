#!/bin/sh
# Shows a ct notify-user window whose message has a URL that wraps over two
# lines, from the development build run as its own instance
# (COWTERM_INSTANCE=notify-user-check, its own IPC names, config and daemon),
# never the installed CowTerm, and captures the display to
# build/renders/notify-user-links.png. The window floats, which
# screencap --window cannot find, so the capture is of the whole display; look
# there to see the link drawn. Then ends that ct and quits the development app.
# Its daemon is left running for the next check.
#
# usage: scripts/show-notify-user-example.sh [build directory]
set -u

build_dir="${1:-build}"
app="$build_dir/Terminal/CowTerm.app"
executable="$app/Contents/MacOS/CowTerm"
instance="notify-user-check"
screenshot="$build_dir/renders/notify-user-links.png"
seconds_to_wait_for_app=30
seconds_between_attempts=1
seconds_for_window_to_draw=2
url="https://example.test/pull-requests/42/files?view=split&path=Lib/Multiplexer/TextSelection.cpp&line=120"
content="The pull request is up at $url. Drag over this text to select it, then press Cmd+C.
A second paragraph after a real line break."

ct() {
    COWTERM_INSTANCE="$instance" "$executable" "$@"
}

scripts/open-cowterm-cleanly.sh "$app" -n --env COWTERM_INSTANCE="$instance"

# Until the app serves its IPC name, ct exits 4 at once.
waited=0
while true; do
    ct notify-user --pane check-pane --title "notify-user check" --content "$content" \
        --options "merge" "wait" > /dev/null &
    ask=$!
    sleep "$seconds_between_attempts"
    waited=$((waited + seconds_between_attempts))
    if kill -0 "$ask" 2> /dev/null || [ "$waited" -ge "$seconds_to_wait_for_app" ]; then
        break
    fi
done

sleep "$seconds_for_window_to_draw"
mkdir -p "$(dirname "$screenshot")"
screencap --out "$screenshot" > /dev/null && echo "screenshot: $screenshot"
kill -TERM "$ask" 2> /dev/null
wait "$ask" 2> /dev/null

pkill -f "^$(cd "$(dirname "$executable")" && pwd)/CowTerm\$" || true
