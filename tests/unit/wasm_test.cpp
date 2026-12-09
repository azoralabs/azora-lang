// The WebAssembly assembler, byte for byte, and the JavaScript host a module gets.
#include "unit.h"

#include "backend/wasm_assembler.h"
#include "backend/wasm_host.h"

#include <cstdio>

using namespace azora;

namespace {

/** The module without its `name` section, as space-separated hexadecimal bytes. */
std::string assembled(const std::string& wat) {
    std::string out;
    try {
        for (unsigned char b : WasmAssembler::assemble(wat, false)) {
            char text[4];
            std::snprintf(text, sizeof text, "%02x ", b);
            out += text;
        }
    } catch (const WasmAssemblyError& error) {
        return "error: " + error.message;
    }
    return out.empty() ? out : out.substr(0, out.size() - 1);
}

const std::string HEADER = "00 61 73 6d 01 00 00 00";

/** The little-endian bytes of [value]. */
template <typename T>
std::string bytes(T value) {
    std::string out;
    unsigned char raw[sizeof value];
    __builtin_memcpy(raw, &value, sizeof value);
    for (unsigned char b : raw) {
        char text[4];
        std::snprintf(text, sizeof text, " %02x", b);
        out += text;
    }
    return out;
}

const std::string hostModule = trimIndent(R"(
    (module
      (import "env" "print_str" (func $print_str (param i32)))
      (import "env" "write_i32" (func $write_i32 (param i32)))
      (import "env" "hostClock" (func $hostClock (result f64)))
      (memory (export "memory") 1)
      (func $main))
)");

}  // namespace

TEST(aFunctionReturningAConstant) {
    EXPECT_EQ(HEADER +
                  " 01 05 01 60 00 01 7f"                // type: () -> i32
                  " 03 02 01 00"                         // function 0 has type 0
                  " 07 0a 01 06 61 6e 73 77 65 72 00 00"  // export "answer" func 0
                  " 0a 06 01 04 00 41 2a 0b",            // code: no locals, i32.const 42, end
              assembled(R"((module
                (func $answer (result i32) (i32.const 42))
                (export "answer" (func $answer))))"));
}

TEST(foldedOperandsComeBeforeTheirInstruction) {
    std::string module = assembled(R"((module
        (func $add (param $a i32) (param $b i32) (result i32)
          (local $t i64)
          (i32.add (local.get $a) (local.get $b)))))");
    // one local run (1 x i64), local.get 0, local.get 1, i32.add, end
    EXPECT(endsWith(module, "01 01 7e 20 00 20 01 6a 0b"));
}

TEST(labelsCountOutwardFromTheBranch) {
    std::string module = assembled(R"((module
        (func $f
          (block $outer
            (loop $inner
              (br_if $outer (i32.const 1))
              (br $inner))))))");
    EXPECT_IN("41 01 0d 01 0c 00 0b 0b", module);
}

TEST(integersAreSignedLeb128FromTheirWidth) {
    std::string module = assembled("(module (func (drop (i32.const 4294967295)) (drop (i64.const -129)) (drop (i32.const 0x7f))))");
    EXPECT_IN("41 7f 1a", module);
    EXPECT_IN("42 ff 7e 1a", module);
    EXPECT_IN("41 ff 00 1a", module);
}

TEST(floatsInEverySpelling) {
    std::string module = assembled(R"((module (func
        (drop (f64.const 1.5)) (drop (f64.const -0x1.8p1)) (drop (f64.const inf))
        (drop (f32.const 3.0)) (drop (f64.const 1.0E-5)))))");
    EXPECT_IN("44" + bytes(1.5), module);
    EXPECT_IN("44" + bytes(-3.0), module);
    EXPECT_IN("44" + bytes(__builtin_inf()), module);
    EXPECT_IN("44" + bytes(1.0E-5), module);
    EXPECT_IN("43" + bytes(3.0f), module);
}

TEST(dataStringsDecodeTheirEscapes) {
    EXPECT(endsWith(assembled(R"((module (memory 1) (data (i32.const 8) "\06\00a\n\u{e9}")))"), "06 00 61 0a c3 a9"));
}

TEST(memoryAccessCarriesItsAlignmentAndOffset) {
    std::string module = assembled("(module (memory 1) (func (i32.store offset=4 (i32.const 0) (i32.const 7)) (drop (i64.load (i32.const 8)))))");
    EXPECT_IN("36 02 04", module);  // i32.store align=4 (2^2) offset=4
    EXPECT_IN("29 03 00", module);  // i64.load align=8 (2^3) offset=0
}

TEST(vectorsAndBulkMemory) {
    std::string module = assembled(R"((module (memory 1) (func (param $v v128) (result i64)
        (memory.copy (i32.const 0) (i32.const 16) (i32.const 4))
        (i64x2.extract_lane 1 (i64x2.replace_lane 1 (v128.const i64x2 0 0) (i64.const 1))))))");
    EXPECT_IN("fc 0a 00 00", module);
    EXPECT_IN("fd 1e 01", module);  // i64x2.replace_lane 1
    EXPECT_IN("fd 1d 01", module);  // i64x2.extract_lane 1
}

TEST(assemblyMistakesNameTheirLine) {
    EXPECT_EQ("error: line 2: unknown instruction 'i32.frobnicate'", assembled("(module\n  (func (i32.frobnicate)))"));
    EXPECT(startsWith(assembled("(module (func (br $nowhere)))"), "error: "));
    EXPECT(startsWith(assembled("(module (func (drop (i32.const 4294967296))))"), "error: "));
}

TEST(theHostNamesEveryImportTheModuleDeclares) {
    EXPECT_EQ((std::vector<std::string>{"print_str", "write_i32", "hostClock"}), WasmHost::importsOf(hostModule));
    EXPECT_EQ((std::vector<std::string>{"a\"b c"}), WasmHost::importsOf("(import \"env\" \"a\\22b\\20c\" (func))"));
}

TEST(printingIsImplementedAndOtherImportsComeFromTheHost) {
    std::string glue = WasmHost::glueFor(hostModule);
    EXPECT(startsWith(glue, "(function azoraHost(write, provided) {"));
    EXPECT_IN("\"print_str\": (p) => write(text(p) + '\\n'),", glue);
    EXPECT_IN("\"write_i32\": (x) => write(String(x)),", glue);
    EXPECT_IN("\"hostClock\": provided[\"hostClock\"] || missing(\"hostClock\"),", glue);
    // Only what the module imports: an unused printer is not in its host.
    EXPECT_NOT_IN("print_i64", glue);
    EXPECT_NOT_IN("args", glue);
}

TEST(aMainThatTakesArgumentsGetsThemFromTheHost) {
    std::string glue = WasmHost::glue({"print_str", "arg_count", "arg_size", "arg_read"});
    EXPECT(startsWith(glue, "(function azoraHost(write, provided, args) {"));
    EXPECT_IN("\"arg_count\": () => argumentBytes.length,", glue);
    EXPECT_IN("\"arg_size\": (i) => argumentBytes[i].length,", glue);
    EXPECT_IN("\"arg_read\": (i, p) => new Uint8Array(memory.buffer, p, argumentBytes[i].length).set(argumentBytes[i]),", glue);
}

TEST(aNameCannotWriteCodeIntoTheHost) {
    // A name can be any string; in the host it is only ever an escaped string literal.
    std::string glue = WasmHost::glue({"x\"] || alert(1) || [\"", "line break"});
    EXPECT_NOT_IN("alert(1) || [\"", glue);
    EXPECT_IN("\"x\\u0022\\u005d\\u0020\\u007c\\u007c\\u0020alert\\u00281\\u0029", glue);
    EXPECT_IN("\\u2028", glue);
}
