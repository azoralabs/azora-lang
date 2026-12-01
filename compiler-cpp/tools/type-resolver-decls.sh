#!/bin/sh
# Regenerates TypeResolver's member declarations from its source files, in Kotlin line order.
cd "$(dirname "$0")/.." && exec python3 tools/member-decls.py src/semantic/type_resolver.h TypeResolver \
    $(ls src/semantic/type_resolver/*.c* | sort)
