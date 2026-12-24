#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::nodes3d {

class PathCurve3D;

// Handle to a `path3d` component, the curve in the space of its node that the nodes with a `pathFollower3d` component travel, as `docs/3d/paths.md` describes. Every method throws as `nodes::Component` does for a component that is gone.
class Path3D final {
  public:
    // How what stands on the path turns around its direction: `Upright` keeps its up as close to the `+y` of the path as the direction allows, as a car on a road does, and `Carried` takes the up along the curve without a twist of its own, so a loop or a vertical climb never flips it, as a roller coaster does. The tilts of the path turn it further.
    enum class Orientation : std::uint8_t {
        Upright,
        Carried,
    };

    // A place on the path in the world, facing along the path with `Vec3::forward()`.
    struct Place {
        math::Vec3 position{};
        math::Quat rotation{};
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Path3D(nodes::Component path);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // The curve in the space of the node, or null for a path without points.
    [[nodiscard]] std::shared_ptr<const math::Spline3D> getSpline() const;

    // Takes the points and the options of the curve as the properties of the component. Throws `std::invalid_argument` for a curve without a direction somewhere, or with fewer joints than the path has tilts.
    void setSpline(const math::Spline3D& spline) const;

    // The length in meters in the space of the node, which is 0 for a path without points.
    [[nodiscard]] float getLength() const;

    // Returns the place at a distance in meters from the start, which stops at the ends of an open path and goes around a closed one. On a node scaled to nothing it turns as it does without the scale. Throws `std::logic_error` for a path without points and `std::invalid_argument` for a distance that is not finite.
    [[nodiscard]] Place getPlace(float distance) const;

    // Returns the distance in meters from the start to the place of the path nearest to a point of the world. Throws `std::logic_error` for a path without points and `std::invalid_argument` for a point that is not finite and for a node scaled to nothing.
    [[nodiscard]] float getClosestDistance(math::Vec3 point) const;

  private:
    [[nodiscard]] std::shared_ptr<const PathCurve3D> requireCurve() const;

    nodes::Component component;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::Path3D::Orientation> : EnumTable<haylen::nodes3d::Path3D::Orientation> {
    static constexpr std::array<Entry, 2> kNames{{{"upright", Value::Upright}, {"carried", Value::Carried}}};
};

} // namespace haylen::core
