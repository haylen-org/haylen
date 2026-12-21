#pragma once

#include <span>
#include <string>
#include <string_view>

#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Checks the values that the physics components of 3D nodes take as they apply them, with sentences that name the property and the component type of a value they refuse.
class ComponentValues3D final {
  public:
    // Each throws `std::invalid_argument` for a number that is not finite.
    static void requireFinite(std::string_view component, std::string_view property, float value);
    static void requireFinite(std::string_view component, std::string_view property, math::Vec3 value);
    static void requireFinite(std::string_view component, std::string_view property, std::span<const math::Vec2> points);

  private:
    [[nodiscard]] static std::string refusal(std::string_view component, std::string_view property, std::string_view expected);
};

} // namespace haylen::physics3d
