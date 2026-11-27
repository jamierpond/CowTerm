#!/bin/sh
# Screenshots what the phone says when machine names do not resolve, from the
# app's invented samples (--sample --sample-name-failure=<state>), not a real
# failure: the overview in each state and the pane screen with its link down,
# portrait and landscape, on the smallest iPhone, into OUTPUT_DIR as
# name-failure-*.png. Build first with scripts/build-ios-simulator.sh. The
# simulator is this script's own, created on first use, so it never takes over
# one another agent is driving.
#
#   scripts/screenshot-ios-name-failures.sh <output-dir>
set -eu
cd "$(dirname "$0")/.."
output_dir="$1"
simulator_name="CowTerm Name Failures"
device_type="iPhone 17e"
runtime=$(xcrun simctl list runtimes | grep -o 'com.apple.CoreSimulator.SimRuntime.iOS-[0-9-]*' | sort -V | tail -1)
settle_seconds=4
overview_states="every-name-no-network every-name-tailscale-off every-name-tailscale-on some-names-tailscale-on some-names-tailscale-off every-name-and-saved-address-tailscale-on some-names-saved-addresses"
pane_states="every-name-tailscale-off every-name-tailscale-on some-names-tailscale-on every-name-and-saved-address-tailscale-on"
mkdir -p "$output_dir"

if ! xcrun simctl list devices | grep -q "$simulator_name ("; then
    xcrun simctl create "$simulator_name" "$device_type" "$runtime" > /dev/null
fi

shoot() {
    file_stem="$1"
    shift
    scripts/run-ios-simulator.sh "$simulator_name" --sample "$@" > /dev/null
    sleep "$settle_seconds"
    scripts/screenshot-ios-simulator.sh "$output_dir/$file_stem.png" "$simulator_name" > /dev/null 2>&1
    echo "$output_dir/$file_stem.png"
}

for orientation in portrait landscape; do
    for state in $overview_states; do
        shoot "name-failure-overview-$state-$orientation" --overview --"$orientation" --sample-name-failure="$state"
    done

    for state in $pane_states; do
        shoot "name-failure-pane-$state-$orientation" --link=unreachable --panes=1 --"$orientation" \
            --sample-name-failure="$state"
    done
done

xcrun simctl shutdown "$(scripts/find-ios-simulator.sh "$simulator_name")"
