#pragma once

#include <array>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The exact bits of a position, or of a vertex and a value of an attribute, which corners of the triangles of a mesh compare by, with both zeros as one.
struct CornerKey3D {
    std::array<std::uint32_t, 5> words{};

    struct Hash {
        [[nodiscard]] std::size_t operator()(const CornerKey3D& key) const noexcept {
            std::size_t hash = 0;
            for (const std::uint32_t word : key.words) {
                hash = hash * 1000003U ^ std::hash<std::uint32_t>{}(word);
            }

            return hash;
        }
    };

    [[nodiscard]] static CornerKey3D ofPosition(math::Vec3 position) noexcept {
        return {{bitsOf(position.x), bitsOf(position.y), bitsOf(position.z), 0U, 0U}};
    }

    [[nodiscard]] static CornerKey3D ofValue(std::uint32_t vertex, math::Vec4 value) noexcept {
        return {{vertex, bitsOf(value.x), bitsOf(value.y), bitsOf(value.z), bitsOf(value.w)}};
    }

    friend auto operator<=>(const CornerKey3D&, const CornerKey3D&) = default;

  private:
    [[nodiscard]] static std::uint32_t bitsOf(float value) noexcept {
        return std::bit_cast<std::uint32_t>(value + 0.0F);
    }
};

} // namespace haylen::graphics3d
