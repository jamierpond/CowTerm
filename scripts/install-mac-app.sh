#!/bin/sh
# Builds and installs CowTerm.app on this Mac, one install at a time:
#   1. takes the install lock beside the prefix, or waits for whoever has it;
#   2. refuses a checkout in the middle of a rebase, merge or cherry-pick;
#   3. runs the build command once and refuses the result if HEAD moved during it;
#   4. copies the built app into a staging folder beside the installed one,
#      signs it (sign-mac-app.sh) and checks it: valid signature, the
#      expected identity, and `--version` naming the commit it was built from;
#   5. swaps it into place in one rename, so the installed path always holds a
#      complete, signed app, then links ct.
# It never stops the daemon or the app: every shell keeps running.
#
#   scripts/install-mac-app.sh <prefix> <bin dir> <signing identity> <built CowTerm.app> <build command...>
set -u
prefix="$1"
bin_dir="$2"
identity="$3"
built_app="$4"
shift 4

repository=$(cd "$(dirname "$0")/.." && pwd)
installed="$prefix/CowTerm.app"
staging="$prefix/.CowTerm.app.staging"
lock="$prefix/.install.lock"
seconds_between_lock_checks=1

fail() {
    echo "install: $*" >&2
    exit 1
}

release_lock() {
    rm -f "$lock"
}

take_lock() {
    mkdir -p "$prefix"
    reported_waiting=no

    until shlock -f "$lock" -p $$; do
        if [ "$reported_waiting" = no ]; then
            echo "install: another CowTerm install (pid $(cat "$lock" 2> /dev/null)) is running; waiting for it to finish."
            reported_waiting=yes
        fi
        sleep "$seconds_between_lock_checks"
    done

    trap release_lock EXIT
    trap 'exit 130' INT TERM
}

check_checkout_is_settled() {
    git_folder=$(git -C "$repository" rev-parse --absolute-git-dir)

    for marker in rebase-merge rebase-apply MERGE_HEAD CHERRY_PICK_HEAD; do
        if [ -e "$git_folder/$marker" ]; then
            fail "$repository is in the middle of a rebase, merge or cherry-pick; finish it, then install again."
        fi
    done
}

describe_checkout() {
    commit=$(git -C "$repository" rev-parse --short=7 HEAD)

    if [ -n "$(git -C "$repository" status --porcelain --untracked-files=no)" ]; then
        echo "$commit with uncommitted changes"
    else
        echo "$commit"
    fi
}

swap_into_place() {
    if [ ! -e "$installed" ]; then
        mv "$staging" "$installed"
        return
    fi

    # renamex_np(RENAME_SWAP) exchanges the two folders in one step.
    python3 -I -c '
import ctypes, sys
libc = ctypes.CDLL(None, use_errno=True)
rename_swap = 0x2
if libc.renamex_np(sys.argv[1].encode(), sys.argv[2].encode(), rename_swap) != 0:
    sys.exit(ctypes.get_errno())
' "$staging" "$installed" || fail "could not swap the new CowTerm.app into $installed; the old one is still there."
    rm -rf "$staging"
}

take_lock
check_checkout_is_settled
checkout_before=$(describe_checkout)
head_before=$(git -C "$repository" rev-parse HEAD)
short_head_before=$(git -C "$repository" rev-parse --short=7 HEAD)

"$@" || fail "the build failed; nothing was installed."

if [ "$(git -C "$repository" rev-parse HEAD)" != "$head_before" ]; then
    fail "the checkout moved from $short_head_before while building, so the build may mix two commits; nothing was installed. Install again."
fi

rm -rf "$staging"
cp -R "$built_app" "$staging" || fail "could not copy $built_app to $staging."
"$repository/scripts/sign-mac-app.sh" "$staging" "$identity"
"$repository/scripts/check-mac-app.sh" "$staging" "$identity" "$short_head_before" \
    || fail "the new CowTerm.app failed its checks; the installed one was left as it was."

swap_into_place
mkdir -p "$bin_dir"
ln -sf "$installed/Contents/MacOS/CowTerm" "$bin_dir/ct"
echo "Installed CowTerm $("$installed/Contents/MacOS/CowTerm" --version) from $checkout_before to $installed (ct -> $bin_dir/ct). The daemon and every shell kept running; quit and reopen CowTerm to use the new app."
