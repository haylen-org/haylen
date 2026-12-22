#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::animation3d {

// The ground that skeleton modifiers stand on, such as the feet of the kind `footPlacement`, as the source-only service `haylen.animation3d.Ground3D`. The 3D physics plugin provides it from the bodies of the physics world of each tree of nodes, and a plugin with a ground of its own provides it instead, so the modifiers never depend on the physics.
class Ground3D {
  public:
    static constexpr std::string_view kService = "haylen.animation3d.Ground3D";

    // Where a ray meets the ground in the world, with the normal of the ground there.
    struct Hit {
        math::Vec3 point{};
        math::Vec3 normal{};
    };

    Ground3D() = default;
    virtual ~Ground3D() = default;
    Ground3D(const Ground3D&) = delete;
    Ground3D& operator=(const Ground3D&) = delete;

    // Casts a ray in the world against the ground of the tree, among the categories of collision that it names or among every category for none, on the frame thread. Returns the hit closest to the start of the ray within its length, or none. Throws `std::invalid_argument` for a name of a category that the app lacks.
    [[nodiscard]] virtual std::optional<Hit> cast(const nodes3d::NodeTree3D& tree, const math::Ray3D& ray, std::span<const std::string> categories) const = 0;
};

} // namespace haylen::animation3d
