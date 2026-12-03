#!/bin/sh
# run-cases.sh [--update] [--show] [--together] [--jobs=N] [case or directory below tests/cases]…
# Builds the compiler and runs its test cases (tests/cases/README.md); all of them
# when none is named. BUILD=debug or BUILD=asan picks another build.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
build=${BUILD:-release}
"$here/build.sh" "$build" >/dev/null
options=
for arg in "$@"; do
    case "$arg" in
        --*) options="$options $arg"; shift ;;
        *) shift; set -- "$@" "$arg" ;;
    esac
done
[ $# -gt 0 ] || set -- .
cd "$here/tests/cases"
# shellcheck disable=SC2086
exec "$here/build/$build/azora" __case $options "$@"
