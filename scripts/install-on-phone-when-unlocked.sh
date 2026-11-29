#!/bin/sh
# Pairs and installs the iPhone app (just ios-pair, just ios-device) once the
# phone is unlocked: tries every few minutes, for up to a night, and stops at
# the first install that works. For a phone locked when a change landed.
# Logs to ~/Library/Logs/cowterm-phone-install.log.
#
#   scripts/install-on-phone-when-unlocked.sh [pond]
set -u
cd "$(dirname "$0")/.."
phone="${1:-pond}"
log="$HOME/Library/Logs/cowterm-phone-install.log"
seconds_between_tries=300
tries=120

for try in $(seq 1 "$tries"); do
    printf '%s try %s\n' "$(date +%H:%M:%S)" "$try" >> "$log"

    if just ios-pair "$phone" >> "$log" 2>&1 && just ios-device "$phone" >> "$log" 2>&1; then
        printf '%s installed on %s\n' "$(date +%H:%M:%S)" "$phone" >> "$log"
        exit 0
    fi

    sleep "$seconds_between_tries"
done

printf '%s gave up: the phone stayed locked\n' "$(date +%H:%M:%S)" >> "$log"
exit 1
