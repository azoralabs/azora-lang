// The IR interpreter's SIMD vectors (std.simd), and `as*` between numbers and
// vectors.
//
// A vector is a ValueVector: one value per lane. Every operation works lane by
// lane with the lane type's own arithmetic - a Float lane in single precision,
// an integer lane wrapped to its width - so the lanes computed here are the
// ones the vector registers of the native and WebAssembly targets compute.
#pragma once

#include "backend/interp_value.h"

#include <string>
#include <vector>

namespace azora::interp {

/** Lane-wise `left op right` of two vectors of one shape; `==` and `!=` answer one Bool for all the lanes. */
Value vectorBinary(IrBinaryOp op, const Value& left, const Value& right);

/** Lane-wise `-` or `~`. */
Value vectorUnary(IrUnaryOp op, const Value& operand);

/** Every lane of the vector [value] converted to the lanes of [to], a shape with as many lanes. */
Value vectorCast(const Value& value, const IrType& to);

/**
 * The bits of [value] read as a [to] of the same size - what `as*` does between
 * numbers and vectors: a real number's IEEE bits, an integer's two's complement,
 * lanes laid out from lane 0 up, least significant byte first.
 */
Value reinterpretBits(const Value& value, const IrType& to);

/** One of the `__simd_*` operations (Intrinsics::SIMD_*) on its evaluated [args]; [type] is the call's. */
Value vectorIntrinsic(const std::string& name, const std::vector<Value>& args, const IrType& type);

}  // namespace azora::interp
