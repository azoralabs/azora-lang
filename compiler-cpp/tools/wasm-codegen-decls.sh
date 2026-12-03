#!/bin/sh
# Regenerates WasmCodegen's member declarations from its source files.
cd "$(dirname "$0")/.." && exec python3 tools/member-decls.py src/backend/wasm_codegen.h WasmCodegen \
    $(ls src/backend/wasm_codegen/*.c* | sort)
