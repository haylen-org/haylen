#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// Pushes the dynamic bodies around a point away from it, like a blast.
class Explosion2D final {
  public:
    enum class Falloff : std::uint8_t {
        None,
        Linear,
        Quadratic,
    };

    // Each body whose category shares a bit with the mask takes the impulse, scaled by the falloff over its distance, at the point of its shapes closest to the center, so bodies hit off center spin. With occlusion, bodies behind other solid shapes of those categories, as seen from the center, are spared.
    struct Options {
        math::Vec2 center{};
        float radius = 100.0F;
        float impulse = 500.0F;
        Falloff falloff = Falloff::Linear;
        bool occlusion = false;
        std::uint32_t mask = ~std::uint32_t{0};
    };

    struct Hit {
        Body2D body;
        math::Vec2 point{};
        math::Vec2 impulse{};
    };

    // Throws `std::invalid_argument` for a radius that is not positive, a number that is not finite or a center out of the reach of the queries of the world.
    static void validate(const PhysicsWorld2D& world, const Options& options);

    // Returns the bodies it pushed with the impulses they took. Throws as `validate` does.
    static std::vector<Hit> apply(PhysicsWorld2D& world, const Options& options);

  private:
    [[nodiscard]] static float scaleAt(const Options& options, float distance) noexcept;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Explosion2D::Falloff> : EnumTable<haylen::physics2d::Explosion2D::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"quadratic", Value::Quadratic}}};
};

} // namespace haylen::core
