#!/bin/sh
# Syntax-checks the LlvmCodegen chunks (src/backend/llvm_codegen/*.cpp), hiding the
# "undeclared" errors for members a later chunk will define. A port-time helper.
cd "$(dirname "$0")/.." || exit 2
tools/llvm-codegen-decls.sh >/dev/null
for f in ${@:-$(ls src/backend/llvm_codegen/*.cpp)}; do
    /usr/bin/clang++ -std=c++20 -Wall -Wextra -Wno-missing-field-initializers -fno-rtti -fwrapv -Isrc -fsyntax-only -ferror-limit=0 -x c++ "$f" 2>&1 \
        | grep -E "error:" | grep -v -E "use of undeclared identifier '[a-z][a-zA-Z0-9]*'|no member named '[a-z][a-zA-Z0-9]*' in 'azora::LlvmCodegen'" \
        | sed "s#^#$(basename $f): #" | head -40
done
