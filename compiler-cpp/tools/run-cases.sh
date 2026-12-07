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
# Under AddressSanitizer on macOS a forked child now and then dies inside fork()
# itself, before any of the compiler's code runs in it (SIGKILL, "crashed on
# child side of fork pre-exec"): the sanitizer holds its stack depot's locks
# across fork(), and the system's own child-side handler allocates before they
# are released - fatal when that allocation's stack is the one that needs a new
# depot block. Many cases in one process fork from a long-lived worker and meet
# it; an allocation that records no stack leaves the depot alone. Run one per
# process, the cases keep every allocation's stack for the reports.
case " $options " in
    *" --together "*)
        if [ "$build" = asan ]; then
            export ASAN_OPTIONS="malloc_context_size=0${ASAN_OPTIONS:+:$ASAN_OPTIONS}"
        fi
        ;;
esac
cd "$here/tests/cases"
# shellcheck disable=SC2086
exec "$here/build/$build/azora" __case $options "$@"
