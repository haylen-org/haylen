#pragma once

#include <array>
#include <span>
#include <string_view>

#include "math/ScalarFloat4.hpp"

// The batch math computes four floats at once with the vector instructions that every processor of an architecture has, which the compiler of each target names: SSE2 on x64, Neon on ARM and the SIMD of WebAssembly, which the web build turns on. A processor without them computes the lanes one at a time. Each class keeps its register in a `Value` struct of its own, since the attributes of a vector type of the compiler do not pass through a template argument, such as the element of a `std::array`.
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#elif defined(__wasm_simd128__)
#include <wasm_simd128.h>
#endif

namespace haylen::math {

#if defined(__SSE2__) || defined(_M_X64)

// Four floats in one register of SSE2.
class Float4 final {
  public:
    struct Value {
        __m128 vector;
    };

    static constexpr std::string_view kInstructions = "SSE2";

    [[nodiscard]] static Value load(std::span<const float, 4> values) noexcept {
        return {_mm_loadu_ps(values.data())};
    }

    static void store(Value value, std::span<float, 4> values) noexcept {
        _mm_storeu_ps(values.data(), value.vector);
    }

    [[nodiscard]] static Value splat(float value) noexcept {
        return {_mm_set1_ps(value)};
    }

    [[nodiscard]] static Value add(Value lhs, Value rhs) noexcept {
        return {_mm_add_ps(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value subtract(Value lhs, Value rhs) noexcept {
        return {_mm_sub_ps(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value multiply(Value lhs, Value rhs) noexcept {
        return {_mm_mul_ps(lhs.vector, rhs.vector)};
    }

    // Clears the sign bit of every lane.
    [[nodiscard]] static Value absolute(Value value) noexcept {
        return {_mm_andnot_ps(_mm_set1_ps(-0.0F), value.vector)};
    }

    [[nodiscard]] static bool anyLess(Value lhs, Value rhs) noexcept {
        return _mm_movemask_ps(_mm_cmplt_ps(lhs.vector, rhs.vector)) != 0;
    }

    [[nodiscard]] static bool anyDifferent(Value lhs, Value rhs) noexcept {
        return _mm_movemask_ps(_mm_cmpneq_ps(lhs.vector, rhs.vector)) != 0;
    }

    // Pairs the lanes of the first two and of the last two values, and then joins the halves of both pairs.
    [[nodiscard]] static std::array<Value, 4> transpose(const std::array<Value, 4>& values) noexcept {
        const __m128 lowFirst = _mm_unpacklo_ps(values[0].vector, values[1].vector);
        const __m128 lowLast = _mm_unpacklo_ps(values[2].vector, values[3].vector);
        const __m128 highFirst = _mm_unpackhi_ps(values[0].vector, values[1].vector);
        const __m128 highLast = _mm_unpackhi_ps(values[2].vector, values[3].vector);
        return {Value{_mm_movelh_ps(lowFirst, lowLast)}, Value{_mm_movehl_ps(lowLast, lowFirst)}, Value{_mm_movelh_ps(highFirst, highLast)}, Value{_mm_movehl_ps(highLast, highFirst)}};
    }
};

#elif defined(__ARM_NEON)

// Four floats in one register of Neon.
class Float4 final {
  public:
    struct Value {
        float32x4_t vector;
    };

    static constexpr std::string_view kInstructions = "Neon";

    [[nodiscard]] static Value load(std::span<const float, 4> values) noexcept {
        return {vld1q_f32(values.data())};
    }

    static void store(Value value, std::span<float, 4> values) noexcept {
        vst1q_f32(values.data(), value.vector);
    }

    [[nodiscard]] static Value splat(float value) noexcept {
        return {vdupq_n_f32(value)};
    }

    [[nodiscard]] static Value add(Value lhs, Value rhs) noexcept {
        return {vaddq_f32(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value subtract(Value lhs, Value rhs) noexcept {
        return {vsubq_f32(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value multiply(Value lhs, Value rhs) noexcept {
        return {vmulq_f32(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value absolute(Value value) noexcept {
        return {vabsq_f32(value.vector)};
    }

    [[nodiscard]] static bool anyLess(Value lhs, Value rhs) noexcept {
        return isAnySet(vcltq_f32(lhs.vector, rhs.vector));
    }

    [[nodiscard]] static bool anyDifferent(Value lhs, Value rhs) noexcept {
        return isAnySet(vmvnq_u32(vceqq_f32(lhs.vector, rhs.vector)));
    }

    // Zips the first value with the third and the second with the fourth, and then both results.
    [[nodiscard]] static std::array<Value, 4> transpose(const std::array<Value, 4>& values) noexcept {
        const float32x4x2_t even = vzipq_f32(values[0].vector, values[2].vector);
        const float32x4x2_t odd = vzipq_f32(values[1].vector, values[3].vector);
        const float32x4x2_t low = vzipq_f32(even.val[0], odd.val[0]);
        const float32x4x2_t high = vzipq_f32(even.val[1], odd.val[1]);
        return {Value{low.val[0]}, Value{low.val[1]}, Value{high.val[0]}, Value{high.val[1]}};
    }

  private:
    // Folds the four lanes of a comparison into one with two bitwise ors, which ARM processors of 32 and 64 bits both have.
    [[nodiscard]] static bool isAnySet(uint32x4_t lanes) noexcept {
        const uint32x2_t folded = vorr_u32(vget_low_u32(lanes), vget_high_u32(lanes));
        return (vget_lane_u32(folded, 0) | vget_lane_u32(folded, 1)) != 0U;
    }
};

#elif defined(__wasm_simd128__)

// Four floats in one vector of the SIMD of WebAssembly.
class Float4 final {
  public:
    struct Value {
        v128_t vector;
    };

    static constexpr std::string_view kInstructions = "WebAssembly SIMD";

    [[nodiscard]] static Value load(std::span<const float, 4> values) noexcept {
        return {wasm_v128_load(values.data())};
    }

    static void store(Value value, std::span<float, 4> values) noexcept {
        wasm_v128_store(values.data(), value.vector);
    }

    [[nodiscard]] static Value splat(float value) noexcept {
        return {wasm_f32x4_splat(value)};
    }

    [[nodiscard]] static Value add(Value lhs, Value rhs) noexcept {
        return {wasm_f32x4_add(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value subtract(Value lhs, Value rhs) noexcept {
        return {wasm_f32x4_sub(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value multiply(Value lhs, Value rhs) noexcept {
        return {wasm_f32x4_mul(lhs.vector, rhs.vector)};
    }

    [[nodiscard]] static Value absolute(Value value) noexcept {
        return {wasm_f32x4_abs(value.vector)};
    }

    [[nodiscard]] static bool anyLess(Value lhs, Value rhs) noexcept {
        return wasm_v128_any_true(wasm_f32x4_lt(lhs.vector, rhs.vector));
    }

    [[nodiscard]] static bool anyDifferent(Value lhs, Value rhs) noexcept {
        return wasm_v128_any_true(wasm_f32x4_ne(lhs.vector, rhs.vector));
    }

    // Pairs the lanes of the first two and of the last two values, and then joins the halves of both pairs.
    [[nodiscard]] static std::array<Value, 4> transpose(const std::array<Value, 4>& values) noexcept {
        const v128_t lowFirst = wasm_i32x4_shuffle(values[0].vector, values[1].vector, 0, 4, 1, 5);
        const v128_t lowLast = wasm_i32x4_shuffle(values[2].vector, values[3].vector, 0, 4, 1, 5);
        const v128_t highFirst = wasm_i32x4_shuffle(values[0].vector, values[1].vector, 2, 6, 3, 7);
        const v128_t highLast = wasm_i32x4_shuffle(values[2].vector, values[3].vector, 2, 6, 3, 7);
        return {Value{wasm_i64x2_shuffle(lowFirst, lowLast, 0, 2)}, Value{wasm_i64x2_shuffle(lowFirst, lowLast, 1, 3)}, Value{wasm_i64x2_shuffle(highFirst, highLast, 0, 2)}, Value{wasm_i64x2_shuffle(highFirst, highLast, 1, 3)}};
    }
};

#else

using Float4 = ScalarFloat4;

#endif

} // namespace haylen::math
