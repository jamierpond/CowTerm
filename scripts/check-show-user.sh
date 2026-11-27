#!/bin/sh
# Proves `ct show-user` end to end without anyone clicking. Opens the
# development build as its own instance (COWTERM_INSTANCE=show-user-check, its
# own IPC names, config and daemon), never the installed CowTerm, then:
#   - shows scripts/check-show-user-page.html, which calls cowterm.respond by
#     itself, and checks ct printed its JSON on one line and exited 0;
#   - checks a page over the size limit exits 2 with a sentence on stderr;
#   - checks an instance nobody serves exits 4;
#   - shows docs/examples/show-user-choice.html and checks the app in front did
#     not change (the window must not take the keyboard), then ends that ct.
# The page windows float, which screencap --window cannot find, so the example
# is captured with the whole display to build/renders/show-user-example.png;
# look there to see it drawn. Then quits the development app. Its daemon is
# left running for the next check.
#
# usage: scripts/check-show-user.sh [build directory]
set -u

build_dir="${1:-build}"
app="$build_dir/Terminal/CowTerm.app"
executable="$app/Contents/MacOS/CowTerm"
instance="show-user-check"
page="scripts/check-show-user-page.html"
title="show-user check"
example_page="docs/examples/show-user-choice.html"
example_title="show-user example"
example_screenshot="$build_dir/renders/show-user-example.png"
seconds_for_example_to_draw=2
expected_answer='{"answer":"picked by itself","number":42,"note":"line one\nline two"}'
seconds_to_wait_for_app=30
seconds_between_attempts=1
oversized_page_bytes=3000000
failures=0

ct() {
    COWTERM_INSTANCE="$instance" "$executable" "$@"
}

report() {
    if [ "$1" = "$2" ]; then
        printf 'ok: %s\n' "$3"
    else
        printf 'FAILED: %s (expected %s, got %s)\n' "$3" "$2" "$1"
        failures=$((failures + 1))
    fi
}

scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT

head -c "$oversized_page_bytes" /dev/zero > "$scratch/oversized.html"
ct show-user "$scratch/oversized.html" --pane check-pane 2> "$scratch/oversized.err"
report "$?" 2 "a page over the limit exits 2: $(cat "$scratch/oversized.err")"

COWTERM_INSTANCE="$instance-nobody-serves" "$executable" show-user "$page" --pane check-pane 2> "$scratch/unreachable.err"
report "$?" 4 "no CowTerm exits 4: $(cat "$scratch/unreachable.err")"

scripts/open-cowterm-cleanly.sh "$app" -n --env COWTERM_INSTANCE="$instance"

# Until the app serves its IPC name, ct exits 4 at once.
waited=0
while true; do
    ct show-user "$page" --title "$title" --pane check-pane > "$scratch/answer" 2> "$scratch/answer.err"
    code=$?
    sleep "$seconds_between_attempts"
    waited=$((waited + seconds_between_attempts))
    if [ "$code" != 4 ] || [ "$waited" -ge "$seconds_to_wait_for_app" ]; then
        break
    fi
done

report "$code" 0 "the page's answer exits 0"
report "$(cat "$scratch/answer")" "$expected_answer" "ct printed the page's JSON on one line"
report "$(wc -l < "$scratch/answer" | tr -d ' ')" 1 "the answer is one line"

# Not through ct(): $! has to be ct itself, and a background job of this
# non-interactive shell ignores SIGINT, so it gets SIGTERM.
COWTERM_INSTANCE="$instance" "$executable" show-user "$example_page" --title "$example_title" \
    --pane check-pane > /dev/null &
example_process=$!
front_app_before="$(lsappinfo front)"
sleep "$seconds_for_example_to_draw"
report "$(lsappinfo front)" "$front_app_before" "the example's window did not take the keyboard"
mkdir -p "$(dirname "$example_screenshot")"
screencap --out "$example_screenshot" > /dev/null && echo "screenshot: $example_screenshot"
kill -TERM "$example_process"
wait "$example_process" 2> /dev/null

pkill -f "^$(cd "$(dirname "$executable")" && pwd)/CowTerm\$" || true

if [ "$failures" -gt 0 ]; then
    echo "$failures check(s) failed"
    exit 1
fi

echo "all show-user checks passed"
