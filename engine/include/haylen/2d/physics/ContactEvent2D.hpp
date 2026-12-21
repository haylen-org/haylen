#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/ContactPoint2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// A contact that began, ended or hit in the last step between two bodies, with the normal that points from the first toward the second, the speed at which they closed in along it and the points where they touch. The shape of each side is the index of the child of the compound of its body that touches, and nothing for a body of another shape. An ended contact keeps only its bodies and shapes.
struct ContactEvent2D {
    static constexpr std::size_t kMaxPoints = 2;

    Body2D first;
    Body2D second;
    std::optional<std::uint32_t> firstShape{};
    std::optional<std::uint32_t> secondShape{};
    math::Vec2 normal{};
    float speed = 0.0F;
    std::array<ContactPoint2D, kMaxPoints> points{};
    std::size_t pointCount = 0;

    [[nodiscard]] std::span<const ContactPoint2D> getPoints() const noexcept {
        return {points.data(), pointCount};
    }
};

} // namespace haylen::physics2d
