#pragma once

#include <concepts>
#include <cstdint>
#include <string_view>

namespace haylen::core {

// The FNV-1a hash of 32 or 64 bits, the one of the engine for the keys of caches, the checksums that find damage in saved files and the hashes of states, and never for security. It mixes a whole number in one step and text byte by byte, and gives the same values on every platform and in every build.
template <typename Value> class Fnv1a final {
    static_assert(std::same_as<Value, std::uint32_t> || std::same_as<Value, std::uint64_t>, "The hash of FNV-1a has 32 or 64 bits.");

  public:
    static constexpr bool kNarrow = std::same_as<Value, std::uint32_t>;
    static constexpr Value kOffsetBasis = static_cast<Value>(kNarrow ? 2166136261ULL : 14695981039346656037ULL);
    static constexpr Value kPrime = static_cast<Value>(kNarrow ? 16777619ULL : 1099511628211ULL);

    constexpr Fnv1a() noexcept = default;

    // Goes on from the value of an earlier hash, such as the key of a parent that the key of a child extends.
    constexpr explicit Fnv1a(Value start) noexcept : value(start) {}

    constexpr void mix(Value number) noexcept {
        value = (value ^ number) * kPrime;
    }

    constexpr void mix(std::string_view bytes) noexcept {
        for (const char byte : bytes) {
            mix(static_cast<Value>(static_cast<unsigned char>(byte)));
        }
    }

    [[nodiscard]] constexpr Value getValue() const noexcept {
        return value;
    }

  private:
    Value value = kOffsetBasis;
};

} // namespace haylen::core
