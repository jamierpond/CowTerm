#!/bin/sh
# Checks a CowTerm.app before it is installed: its signature is valid, it is
# signed by the expected identity when that identity is in this Mac's
# keychains, and `CowTerm --version` runs and names the expected commit.
# Prints what failed and exits 1, or exits 0.
#
#   scripts/check-mac-app.sh <CowTerm.app> <signing identity> <short commit>
set -u
app="$1"
identity="$2"
commit="$3"

if ! codesign --verify --strict "$app" 2> /dev/null; then
    echo "check: $app has no valid signature."
    exit 1
fi

if [ -n "$identity" ] && security find-identity -v -p codesigning | grep -qF "$identity"; then
    if ! codesign -dv --verbose=2 "$app" 2>&1 | grep -qF "Authority=$identity"; then
        echo "check: $app is not signed by $identity."
        exit 1
    fi
fi

version=$("$app/Contents/MacOS/CowTerm" --version 2>&1) || {
    echo "check: $app/Contents/MacOS/CowTerm --version failed: $version"
    exit 1
}

case "$version" in
    *"+$commit"*) ;;
    *)
        echo "check: $app says '$version', not built from $commit."
        exit 1
        ;;
esac
