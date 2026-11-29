#!/bin/sh
# Screenshots the phone's Claude screen against real hosts: the session list
# (--claude), then the chat of the newest running session (--claude-chat), in
# this script's own simulator, so it never takes over one another agent is
# driving. The phone reaches each host's claude-agent-host over its in-app ssh,
# signing in with $SSH_AUTH_SOCK's agent. Its first host gets a throwaway pane
# (the probe's, killed at the end) for the phone to open, so no pane someone
# uses changes size. Build first with scripts/build-ios-simulator.sh.
#
# A host only ~/.ssh/config knows ("tamby") does not resolve in the simulator:
# name it user@name=address ("jamiepond@tamby=jamies-mac-mini.tail8acf23.ts.net").
#
#   scripts/screenshot-ios-claude.sh <user@host[,user@host...]> <output-dir>
set -eu
cd "$(dirname "$0")/.."
destinations="$1"
output_dir="$2"
first_destination="${destinations%%,*}"
simulator_name="CowTerm Claude"
device_type="iPhone 17e"
pane="claude-screen-test-$$"
seconds_for_the_list=45
seconds_for_the_chat=40
runtime=$(xcrun simctl list runtimes | grep -o 'com.apple.CoreSimulator.SimRuntime.iOS-[0-9]*-[0-9]*' | sort -V | tail -1)
mkdir -p "$output_dir"

if ! xcrun simctl list devices | grep -q "$simulator_name ("; then
    xcrun simctl create "$simulator_name" "$device_type" "$runtime" > /dev/null
fi

device=$(scripts/find-ios-simulator.sh "$simulator_name")
cmake --build build --target CowTermEmbeddedSshProbe > /dev/null
probe="build/Tests/CowTermEmbeddedSshProbe"
"$probe" "$first_destination" --leave-pane "$pane" | grep -v "^  "
trap 'xcrun simctl shutdown "$device" 2> /dev/null || true; "$probe" "$first_destination" --kill-pane "$pane" | grep -v "^  "' EXIT

if ! xcrun simctl list devices booted | grep -q "$device"; then
    xcrun simctl boot "$device"
fi

launch() {
    SIMCTL_CHILD_COWTERM_DESTINATION="$destinations" \
    SIMCTL_CHILD_COWTERM_PANE="$pane" \
    SIMCTL_CHILD_COWTERM_AGENT_SOCKET="${SSH_AUTH_SOCK:-}" \
    SIMCTL_CHILD_COWTERM_KNOWN_HOSTS="$HOME/.ssh/known_hosts" \
        scripts/run-ios-simulator.sh "$simulator_name" "$@" > /dev/null
}

launch --claude --portrait
sleep "$seconds_for_the_list"
scripts/screenshot-ios-simulator.sh "$output_dir/claude-list-portrait.png" "$simulator_name"

launch --claude-chat --portrait
sleep "$seconds_for_the_chat"
scripts/screenshot-ios-simulator.sh "$output_dir/claude-chat-portrait.png" "$simulator_name"
grep -i "claude\|phone:" build-ios-sim/CowTermMobile.log | tail -5 || true
