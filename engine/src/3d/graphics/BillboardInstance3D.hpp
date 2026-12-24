#pragma once

#include <optional>
#include <span>

#include "3d/graphics/PartInstance3D.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The one instance that a sprite or a text of 3D keeps in the world that holds it.
class BillboardInstance3D final {
  public:
    // Adds the instance or gives it what changed, with the layers, the shadows, the visibility and the culling that the billboard says.
    void show(RenderWorld3D& world, const Billboard3D& billboard, std::span<const Material3D> materials, RenderWorld3D::InstanceOptions options);
    void remove(RenderWorld3D& world) noexcept;
    [[nodiscard]] bool holds(MeshInstance3D value) const noexcept {
        return instance.holds(value);
    }

    // Where the ray meets a rectangle on the plane of the mesh, with `y` up, which lies as the vertex stage of the billboard lays it for the camera of the options, or nothing. The hit has the place in the rectangle as its texture coordinates, from the top left at 0 to the bottom right at 1.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const Billboard3D& billboard, const math::Rect2D& area, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const;

    // Where the ray meets the nearest triangle of a mesh that stays as its transform turns it, such as the quads of the letters of a text along a path, or nothing. The hit has no texture coordinates.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const Billboard3D& billboard, const MeshData3D& data, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const;

    // The instance when a frustum of the world reaches the rectangle or the mesh, which lies as a ray meets it, or holds all of it where the options ask for whole things, or nothing. A billboard that turns lies nowhere without the camera of the options.
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const Billboard3D& billboard, const math::Rect2D& area, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const;
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const Billboard3D& billboard, const MeshData3D& data, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const;

  private:
    // The least lengths that `haylen/3d/billboard3d.glsl` tells an axis from none by: the squared length of the axis across the view and the length of the level line.
    static constexpr float kLeastAcross = 1e-8F;
    static constexpr float kLeastLevel = 1e-4F;

    // The axes and the position of what the person looks from.
    struct Viewer {
        math::Vec3 position{};
        math::Vec3 right{};
        math::Vec3 up{};
    };

    // Whether the options reach the billboard while a world shows it.
    [[nodiscard]] bool isReached(const Billboard3D& billboard, const RenderWorld3D::RaycastOptions& options) const noexcept;

    [[nodiscard]] static Viewer findViewer(math::Vec3 center, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options);

    // The matrix that lays the plane of the mesh in the world, as `haylen_billboard` of `haylen/3d/billboard3d.glsl` does, or nothing for one that keeps its size on a screen that the options do not name.
    [[nodiscard]] static std::optional<math::Mat4> place(const Billboard3D& billboard, const math::Mat4& model, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options);

    // Whether the matrix squashes the plane of the mesh to a line or a point, which no ray meets.
    [[nodiscard]] static bool isCollapsed(const math::Mat4& transform) noexcept;

    // The cosine and the sine of the angle that a flat thing leans to the side by.
    [[nodiscard]] static math::Vec2 getLean(math::Vec3 right, math::Vec3 up) noexcept;

    PartInstance3D instance;
};

} // namespace haylen::graphics3d
