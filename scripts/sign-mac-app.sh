#!/bin/sh
# Signs an installed CowTerm.app with one stable identity, so macOS keeps its
# privacy grants (Full Disk Access) across installs: an ad-hoc signature names
# the exact build, a certificate's names the certificate and bundle id.
# No timestamp server and no notarisation, so nothing touches the network.
# Without a usable identity the app stays ad-hoc signed and the install goes on.
#
#   scripts/sign-mac-app.sh <CowTerm.app> <identity: a certificate name or SHA-1>
set -u
app="$1"
identity="${2:-}"
daemon_identifier="audio.pond.cowterm.daemon"

unsigned_consequence="so macOS will drop its Full Disk Access on the next install."

sign_bundle() {
    codesign --force --timestamp=none --sign "$1" --identifier "$daemon_identifier" \
        "$app/Contents/MacOS/CowTermDaemon" \
        && codesign --force --timestamp=none --sign "$1" "$app"
}

# The linker's own ad-hoc signature does not seal the bundle, which fails
# `codesign --verify`; an ad-hoc signature from codesign does.
sign_ad_hoc() {
    echo "CowTerm.app is ad-hoc signed ($1), $unsigned_consequence"
    sign_bundle - 2> /dev/null
}

if [ -z "$identity" ]; then
    sign_ad_hoc "no signing identity given"
    exit 0
fi

if ! security find-identity -v -p codesigning | grep -qF "$identity"; then
    sign_ad_hoc "no '$identity' signing identity in this Mac's keychains"
    exit 0
fi

if sign_bundle "$identity" 2> /dev/null; then
    echo "Signed CowTerm.app as $identity"
else
    sign_ad_hoc "signing as $identity failed"
fi
