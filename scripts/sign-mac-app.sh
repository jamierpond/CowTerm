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

if [ -z "$identity" ]; then
    echo "CowTerm.app is ad-hoc signed (no signing identity given), $unsigned_consequence"
    exit 0
fi

if ! security find-identity -v -p codesigning | grep -qF "$identity"; then
    echo "CowTerm.app is ad-hoc signed (no '$identity' signing identity in this Mac's keychains), $unsigned_consequence"
    exit 0
fi

if codesign --force --timestamp=none --sign "$identity" --identifier "$daemon_identifier" \
        "$app/Contents/MacOS/CowTermDaemon" \
    && codesign --force --timestamp=none --sign "$identity" "$app"; then
    echo "Signed CowTerm.app as $identity"
else
    echo "Signing CowTerm.app as $identity failed, so it stays ad-hoc signed, $unsigned_consequence"
fi
