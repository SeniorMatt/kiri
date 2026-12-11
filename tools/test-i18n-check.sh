#!/bin/sh
# Test that tools/i18n-check.sh fails without gettext when CI=true and only skips otherwise (PATH holds just sh's own tools).
# Run: sh tools/test-i18n-check.sh
set -u
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT
fail=0
for t in dirname sed ls; do ln -s "$(command -v $t)" "$tmp/$t"; done
check() { # name want-status env...
    _n=$1 _w=$2; shift 2
    env -i PATH="$tmp" "$@" "$(command -v sh)" "$here/i18n-check.sh" >/dev/null 2>&1; _s=$?
    if [ "$_s" = "$_w" ]; then echo "ok   $_n"; else echo "FAIL $_n: exit $_s, want $_w"; fail=1; fi
}
check "no gettext, CI=true" 1 CI=true
check "no gettext, local" 0 CI=
exit $fail
