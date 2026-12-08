#!/bin/sh
# Syntax-checks the TypeResolver chunks (src/semantic/type_resolver/*.cpp), hiding the
# "undeclared" errors for members a later chunk will define. A port-time helper.
cd "$(dirname "$0")/.." || exit 2
tools/type-resolver-decls.sh >/dev/null
for f in ${@:-$(ls src/semantic/type_resolver/*.cpp)}; do
    /usr/bin/clang++ -std=c++20 -Wall -Wextra -Wno-missing-field-initializers -fno-rtti -fwrapv -Isrc -fsyntax-only -ferror-limit=0 -x c++ "$f" 2>&1 \
        | grep -E "error:" | grep -v -E "use of undeclared identifier '[a-z][a-zA-Z]*'|no member named '[a-z][a-zA-Z]*' in 'azora::TypeResolver'" \
        | sed "s#^#$(basename $f): #" | head -40
done
