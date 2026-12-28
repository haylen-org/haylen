#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes {

// Reads the values of the keys of the description of a node, which the trees of both dimensions read their local state with, and throws `std::invalid_argument` naming the node by its path and the key for a value of another shape. A key that the description leaves out reads as the fallback.
class DescriptionReader final {
  public:
    // Names the key of the node, such as `The key "x" of the node "tank/turret"`, for the sentences of every refusal.
    [[nodiscard]] static std::string describe(std::string_view path, std::string_view key);

    // The path of a node joins the names of the nodes above it, and a name that is no text reads as empty here, since its own check names it.
    [[nodiscard]] static std::string pathOf(const core::Json& description, const std::string& parent);

    [[nodiscard]] static float number(const core::Json& description, std::string_view key, float fallback, std::string_view path);

    // A whole number that an `int` holds, such as a layer, so a fraction never truncates and no number wraps.
    [[nodiscard]] static int integer(const core::Json& description, std::string_view key, int fallback, std::string_view path);

    // A whole number from 0 that 32 bits hold, such as a mask of layers.
    [[nodiscard]] static std::uint32_t mask(const core::Json& description, std::string_view key, std::uint32_t fallback, std::string_view path);
    [[nodiscard]] static bool flag(const core::Json& description, std::string_view key, bool fallback, std::string_view path);
    [[nodiscard]] static math::Color color(const core::Json& description, std::string_view key, math::Color fallback, std::string_view path);
    [[nodiscard]] static math::Vec3 vec3(const core::Json& description, std::string_view key, math::Vec3 fallback, std::string_view path);

    // A rotation as `x`, `y`, `z` and `w`, normalized, which refuses one without a length.
    [[nodiscard]] static math::Quat quat(const core::Json& description, std::string_view key, math::Quat fallback, std::string_view path);

  private:
    [[nodiscard]] static float toFloat(const core::Json& value, std::string_view key, std::string_view path);
};

} // namespace haylen::nodes
