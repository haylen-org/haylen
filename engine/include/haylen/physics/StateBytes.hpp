#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <span>
#include <type_traits>
#include <vector>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics {

// The bytes of the saved state of a physics world of either dimension, which the simulations of the backends and the helpers of the world write and read. The state never leaves the process, so a value goes as its bytes and a list as its count and its values.
class StateBytes final {
  public:
    StateBytes() = delete;

    template <typename Value> static void write(std::vector<std::byte>& bytes, const Value& value) {
        static_assert(std::is_trivially_copyable_v<Value>, "A saved state holds only values that copy as bytes.");
        const std::span<const std::byte> raw = std::as_bytes(std::span(&value, 1));
        bytes.insert(bytes.end(), raw.begin(), raw.end());
    }

    template <typename Value> static void writeList(std::vector<std::byte>& bytes, std::span<const Value> values) {
        static_assert(std::is_trivially_copyable_v<Value>, "A saved state holds only values that copy as bytes.");
        write(bytes, static_cast<std::uint64_t>(values.size()));
        const std::span<const std::byte> raw = std::as_bytes(values);
        bytes.insert(bytes.end(), raw.begin(), raw.end());
    }

    // Reads a value from the front of the bytes and moves past it, or returns false when the bytes end first.
    template <typename Value> [[nodiscard]] static bool read(std::span<const std::byte>& bytes, Value& value) {
        static_assert(std::is_trivially_copyable_v<Value>, "A saved state holds only values that copy as bytes.");
        if (bytes.size() < sizeof(Value)) {
            return false;
        }

        std::memcpy(&value, bytes.data(), sizeof(Value));
        bytes = bytes.subspan(sizeof(Value));
        return true;
    }

    // Reads a list that `writeList` wrote into the values, which keep their memory when they shrink, or returns false when the bytes end first.
    template <typename Value> [[nodiscard]] static bool readList(std::span<const std::byte>& bytes, std::vector<Value>& values) {
        static_assert(std::is_trivially_copyable_v<Value>, "A saved state holds only values that copy as bytes.");
        std::uint64_t count = 0;
        if (!read(bytes, count) || count > bytes.size() / sizeof(Value)) {
            return false;
        }

        values.resize(static_cast<std::size_t>(count));
        const std::span<std::byte> raw = std::as_writable_bytes(std::span(values));
        std::ranges::copy(bytes.first(raw.size()), raw.begin());
        bytes = bytes.subspan(raw.size());
        return true;
    }

    // Mixes the bits of the numbers, so numbers that differ in their last bit hash apart and the same numbers hash the same on every platform.
    static void mix(core::Fnv1a<std::uint64_t>& hash, std::initializer_list<float> values) noexcept {
        for (const float value : values) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }
};

} // namespace haylen::physics
