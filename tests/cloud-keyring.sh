#!/bin/sh
# Run the HTTPS tests against a disposable keyring on a separate session bus.
set -eu
cd "$(dirname "$0")/.."
sandbox=$(mktemp -d)
trap 'rm -rf "$sandbox"' EXIT
export HOME="$sandbox" XDG_RUNTIME_DIR="$sandbox/run" XDG_DATA_HOME="$sandbox/data"
export XDG_CONFIG_HOME="$sandbox/config" XDG_CACHE_HOME="$sandbox/cache"
mkdir -m700 "$XDG_RUNTIME_DIR"
unset GNOME_KEYRING_CONTROL
dbus-run-session -- sh -ec '
    printf "temporary test keyring" | gnome-keyring-daemon --unlock --components=secrets >/dev/null
    DAYNOTE_TEST_PRIVATE_KEYRING=1 /usr/bin/python3 tests/cloud.py -v
'
