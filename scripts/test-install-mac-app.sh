#!/bin/sh
# Tests scripts/install-mac-app.sh against a scratch prefix, never the
# installed CowTerm: a built app is installed whole, signed and checked; a
# second install waits for the first; a failed build or a failed check leaves
# the installed app as it was. Prints each case and exits 1 if any failed.
#
#   scripts/test-install-mac-app.sh <built CowTerm.app> <signing identity>
set -u
built_app="$1"
identity="$2"
repository=$(cd "$(dirname "$0")/.." && pwd)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/cowterm-install-test.XXXXXX")
prefix="$scratch/prefix"
bin_dir="$scratch/bin"
install="$repository/scripts/install-mac-app.sh"
seconds_the_first_build_takes=3
failures=0

trap 'rm -rf "$scratch"' EXIT

report() {
    if [ "$2" = yes ]; then
        echo "pass: $1"
    else
        echo "FAIL: $1"
        failures=$((failures + 1))
    fi
}

holds() {
    if "$@"; then
        echo yes
    else
        echo no
    fi
}

installs_whole() {
    "$install" "$prefix" "$bin_dir" "$identity" "$built_app" true > "$scratch/first.log" 2>&1 \
        && codesign --verify --strict "$prefix/CowTerm.app" \
        && [ -L "$bin_dir/ct" ] \
        && [ ! -e "$prefix/.CowTerm.app.staging" ] \
        && grep -q "^Installed CowTerm ct .*+$(git -C "$repository" rev-parse --short=7 HEAD)" "$scratch/first.log"
}

second_install_waits_for_the_first() {
    "$install" "$prefix" "$bin_dir" "$identity" "$built_app" sleep "$seconds_the_first_build_takes" \
        > "$scratch/slow.log" 2>&1 &
    slow=$!
    until [ -e "$prefix/.install.lock" ]; do
        sleep 0.1
    done
    "$install" "$prefix" "$bin_dir" "$identity" "$built_app" true > "$scratch/second.log" 2>&1
    second_status=$?
    wait "$slow"
    slow_status=$?
    [ "$slow_status" -eq 0 ] && [ "$second_status" -eq 0 ] \
        && grep -q "another CowTerm install (pid $slow) is running; waiting" "$scratch/second.log"
}

failed_build_leaves_the_app() {
    before=$(stat -f %i "$prefix/CowTerm.app")
    ! "$install" "$prefix" "$bin_dir" "$identity" "$built_app" false > /dev/null 2>&1 \
        && [ "$(stat -f %i "$prefix/CowTerm.app")" = "$before" ]
}

failed_check_leaves_the_app() {
    broken="$scratch/Broken.app"
    cp -R "$built_app" "$broken"
    printf '#!/bin/sh\nexit 1\n' > "$broken/Contents/MacOS/CowTerm"
    before=$(stat -f %i "$prefix/CowTerm.app")
    ! "$install" "$prefix" "$bin_dir" "$identity" "$broken" true > /dev/null 2>&1 \
        && [ "$(stat -f %i "$prefix/CowTerm.app")" = "$before" ] \
        && codesign --verify --strict "$prefix/CowTerm.app"
}

report "a built app is installed whole, signed, checked and named by its commit" "$(holds installs_whole)"
report "a second install waits for the first and both finish" "$(holds second_install_waits_for_the_first)"
report "a failed build leaves the installed app as it was" "$(holds failed_build_leaves_the_app)"
report "an app that fails its checks is not installed" "$(holds failed_check_leaves_the_app)"

[ "$failures" -eq 0 ]
