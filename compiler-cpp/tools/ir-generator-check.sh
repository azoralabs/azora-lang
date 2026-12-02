#!/bin/sh
# Syntax-checks the IrGenerator chunks (src/ir/ir_generator/*.cpp), hiding the
# "undeclared" errors for members a later chunk will define. A port-time helper.
cd "$(dirname "$0")/.." || exit 2
tools/ir-generator-decls.sh >/dev/null
for f in ${@:-$(ls src/ir/ir_generator/*.cpp)}; do
    /usr/bin/clang++ -std=c++20 -Wall -Wextra -Wno-missing-field-initializers -fno-rtti -fwrapv -Isrc -fsyntax-only -ferror-limit=0 -x c++ "$f" 2>&1 \
        | grep -E "error:" | grep -v -E "use of undeclared identifier '[a-z][a-zA-Z]*'|no member named '[a-z][a-zA-Z]*' in 'azora::IrGenerator'" \
        | sed "s#^#$(basename $f): #" | head -40
done
