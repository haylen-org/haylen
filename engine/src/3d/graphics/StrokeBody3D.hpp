#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/PartInstance3D.hpp"
#include "3d/graphics/PointScale3D.hpp"
#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class StrokeKit3D;

// The mesh and the instance of a `Lines3D` or a `Points3D`, and where rays and frustums meet its pieces, the segments of lines or the points. The parts that show the same data share its mesh until one of them changes the data in place, which then writes into a mesh of its own that grows with the data.
class StrokeBody3D final {
  public:
    // What the mesh of a part holds: the data by which parts share it, whether the data changed in place, the box around the points, how far the part draws past them in meters of the mesh, and how many pieces it has, with the indices of one.
    struct Shape {
        std::shared_ptr<const void> data{};
        bool changing = false;
        math::Box3D box{};
        float reach = 0.0F;
        std::size_t pieces = 0;
        std::size_t indices = 0;
    };

    // Write the vertices of every piece into data with room for a count of pieces, and the indices of a count of pieces.
    struct Writers {
        core::FunctionRef<void(std::size_t, MeshData3D&)> vertices;
        void (*indices)(std::size_t, std::vector<std::uint32_t>&) = nullptr;
    };

    // One piece in the space of the mesh: its two ends, the same for a point, their widths and the place that a hit names it by.
    struct Piece {
        math::Vec3 from{};
        math::Vec3 to{};
        float fromWidth = 0.0F;
        float toWidth = 0.0F;
        std::uint32_t place = 0;
    };

    // How far the bounds of a mesh reach past its points for a part that draws as far past them, in steps that double, so a width that changes in every frame seldom makes other bounds, and 0 for sizes of the screen, which no bounds hold.
    [[nodiscard]] static float roundReach(const DrawOptions3D& draw, float reach) noexcept;

    // Gives the part the mesh of its data.
    void build(StrokeKit3D& kit, const Shape& shape, const Writers& writers);

    // Shows the mesh in the world as the options of the drawing say.
    void show(RenderWorld3D& world, const DrawOptions3D& draw, std::span<const Material3D> materials, RenderWorld3D::InstanceOptions options);
    void leave(RenderWorld3D& world) noexcept;
    [[nodiscard]] bool holds(MeshInstance3D value) const noexcept {
        return instance.holds(value);
    }

    // The piece that the ray meets within half its width there and the thresholds of the options, or nothing. Among the pieces under the ray itself the nearest one wins, and otherwise the one that the ray misses by the smallest share of what it may. The hit has the place of the piece as its triangle and the share of the way along it as the first texture coordinate.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const DrawOptions3D& draw, std::size_t count, core::FunctionRef<Piece(std::size_t)> get, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const;

    // The instance when the frustum reaches the middle of a piece, or holds every one of them where the options ask for whole things.
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const DrawOptions3D& draw, std::size_t count, core::FunctionRef<Piece(std::size_t)> get, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const;

  private:
    // The most that a mesh of its own grows by at once, as a divisor of the pieces it needs, so data that grows a little in each frame seldom makes a new mesh.
    static constexpr std::size_t kGrowthShare = 2;

    // Where a ray passes a piece: how far along the ray and along the piece, how far it misses the middle in meters, and how much of that the width of the piece and the thresholds allow.
    struct Pass {
        float distance = 0.0F;
        float share = 0.0F;
        float miss = 0.0F;
        float drawn = 0.0F;
        float allowed = 0.0F;
    };

    // What tells how wide a piece is in meters of the world.
    struct Measure {
        PointScale3D points;
        float scale = 1.0F;
        bool screenSize = false;
        float threshold = 0.0F;
        float screenThreshold = 0.0F;

        // Half the width that draws at a point of the world, and that width with the thresholds.
        [[nodiscard]] float getDrawn(math::Vec3 point, float width) const noexcept;
        [[nodiscard]] float getAllowed(math::Vec3 point, float width) const noexcept;
    };

    [[nodiscard]] static std::optional<Pass> meet(const math::Ray3D& ray, const Piece& piece, const Measure& measure) noexcept;

    PartInstance3D instance;
    Mesh3D mesh;

    // The pieces that a mesh of its own holds room for, 0 for a shared one.
    std::size_t capacity = 0;
};

} // namespace haylen::graphics3d
