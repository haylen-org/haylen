#pragma once

#include <cstdint>

namespace haylen::ui {

// What a change of a node makes its GUI work out again: its look, its resolved style, its size and place, its children or what screen readers hear of it. A change marks only what it affects, so a color that changes never lays anything out.
class Invalidation final {
  public:
    static const Invalidation kNone;
    static const Invalidation kPaint;
    static const Invalidation kStyle;
    static const Invalidation kLayout;
    static const Invalidation kStructure;
    static const Invalidation kAccessibility;

    constexpr Invalidation() noexcept = default;

    // Whether this holds any part of the other.
    [[nodiscard]] constexpr bool has(Invalidation other) const noexcept {
        return (bits & other.bits) != 0U;
    }
    [[nodiscard]] constexpr bool isEmpty() const noexcept {
        return bits == 0U;
    }

    friend constexpr Invalidation operator|(Invalidation lhs, Invalidation rhs) noexcept {
        return Invalidation(static_cast<std::uint8_t>(lhs.bits | rhs.bits));
    }
    friend constexpr Invalidation& operator|=(Invalidation& lhs, Invalidation rhs) noexcept {
        lhs.bits = static_cast<std::uint8_t>(lhs.bits | rhs.bits);
        return lhs;
    }
    friend constexpr bool operator==(Invalidation, Invalidation) = default;

  private:
    explicit constexpr Invalidation(std::uint8_t value) noexcept : bits(value) {}

    std::uint8_t bits = 0;
};

inline constexpr Invalidation Invalidation::kNone{};
inline constexpr Invalidation Invalidation::kPaint{std::uint8_t{1U << 0U}};
inline constexpr Invalidation Invalidation::kStyle{std::uint8_t{1U << 1U}};
inline constexpr Invalidation Invalidation::kLayout{std::uint8_t{1U << 2U}};
inline constexpr Invalidation Invalidation::kStructure{std::uint8_t{1U << 3U}};
inline constexpr Invalidation Invalidation::kAccessibility{std::uint8_t{1U << 4U}};

} // namespace haylen::ui
