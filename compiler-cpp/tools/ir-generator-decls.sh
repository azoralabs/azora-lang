#!/bin/sh
# Regenerates IrGenerator's member declarations from its source files, in Kotlin line order.
cd "$(dirname "$0")/.." && exec python3 tools/member-decls.py src/ir/ir_generator.h IrGenerator \
    $(ls src/ir/ir_generator/*.c* | sort)
