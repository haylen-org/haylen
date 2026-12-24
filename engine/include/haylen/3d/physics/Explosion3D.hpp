#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// A blast that pushes the dynamic bodies around a point of a 3D world away from it at once, in C++ without a call for each body.
class Explosion3D final {
  public:
    // How the impulse fades toward the radius: not at all, linearly, or with the square of the share of the radius.
    enum class Falloff : std::uint8_t {
        None,
        Linear,
        Quadratic,
    };

    // The impulse is in newton seconds at the center. A blast that occludes spares the bodies behind other bodies, as a ray from the center sees them, and a body that holds the center shields every other.
    struct Options {
        math::Vec3 center{};
        float radius = 5.0F;
        float impulse = 100.0F;
        Falloff falloff = Falloff::Linear;
        bool occlusion = false;
        std::uint32_t mask = ~std::uint32_t{0};
    };

    // A body that the blast pushed, the point of its surface that the blast reached and the impulse it took there.
    struct Hit {
        Body3D body;
        math::Vec3 point{};
        math::Vec3 impulse{};
    };

    // Pushes every awake or sleeping dynamic body whose shape reaches into the sphere of the blast at the point of its surface that faces the center, so a body hit off its middle spins, with the strength that the blast has at the nearest side of the body, and returns what it pushed. Throws `std::invalid_argument` for a center that a query refuses, a radius that is not positive and finite or an impulse that is not finite, and `std::logic_error` once the world is destroyed.
    [[nodiscard]] static std::vector<Hit> explode(PhysicsWorld3D& world, const Options& options);

  private:
    [[nodiscard]] static float fade(Falloff falloff, float share) noexcept;

    // Where a ray from the center toward the point enters the body within the radius, whatever stands before it, or nothing for a ray that misses the body.
    [[nodiscard]] static std::optional<RaycastHit3D> findSurface(PhysicsWorld3D& world, const Body3D& body, const Options& options, math::Vec3 toward, std::vector<RaycastHit3D>& surfaces);
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Explosion3D::Falloff> : EnumTable<haylen::physics3d::Explosion3D::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"quadratic", Value::Quadratic}}};
};

} // namespace haylen::core
