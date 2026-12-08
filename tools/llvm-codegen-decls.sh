#!/bin/sh
# Regenerates LlvmCodegen's member declarations from its source files, in source line order.
cd "$(dirname "$0")/.." && exec python3 tools/member-decls.py src/backend/llvm_codegen.h LlvmCodegen \
    $(ls src/backend/llvm_codegen/*.c* | sort)
