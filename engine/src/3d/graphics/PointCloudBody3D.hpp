#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

#include "3d/graphics/PointImage3D.hpp"
#include "3d/graphics/PointNodes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class PointCloudKit3D;
class PointScale3D;

// The nodes of a `PointCloud3D` that draw, each as an instance of its cube in the world, with the table by which the shader finds how far apart the points around each one lie, and where rays and frustums meet its points.
class PointCloudBody3D final {
  public:
    // A node that draws, with its first block in the pool and the octants whose node draws too.
    struct Drawn {
        std::uint32_t node = 0;
        std::uint32_t block = 0;
        std::uint8_t children = 0;

        friend bool operator==(const Drawn&, const Drawn&) = default;
    };

    // How far the points of a node reach past its cube, as a share of its size: half the width of the widest ones of a node of few points.
    static constexpr float kReach = 0.75F;

    explicit PointCloudBody3D(std::uint64_t number) noexcept : id(number) {}

    // A number that no other cloud has.
    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }

    // Takes the nodes of other data, or none, which draw once a plan picked them. Rays and frustums meet nothing of the old ones from here on.
    void setNodes(std::shared_ptr<PointNodes3D> value);
    [[nodiscard]] const std::shared_ptr<PointNodes3D>& getNodes() const noexcept {
        return nodes;
    }

    // What the plan of the kit picks the nodes by.
    void setDetail(float spacing, bool shadows) noexcept;
    [[nodiscard]] float getPixelSpacing() const noexcept {
        return pixelSpacing;
    }
    [[nodiscard]] bool isCastingShadows() const noexcept {
        return castsShadows;
    }

    // Start and end the nodes that a plan gives the body, in any order.
    void beginNodes() noexcept;
    void addNode(const Drawn& node) {
        next.push_back(node);
    }
    void endNodes();

    // Shows the nodes in the world as the options say. The look tells that they changed besides the transform and the color.
    void show(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options, bool lookChanged);
    void leave(RenderWorld3D& world) noexcept;
    [[nodiscard]] bool holds(MeshInstance3D instance) const noexcept;

    // The point that the ray meets within half its width and the thresholds of the options, or nothing. The hit has the place of the point in the data as its triangle.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const PointCloudKit3D& kit, const PointCloud3D::Options& cloud, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const;

    // An instance when the frustum reaches the middle of a point, or holds every point that draws where the options ask for whole things.
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const PointCloudKit3D& kit, const PointCloud3D::Options& cloud, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const;

  private:
    // A node with its instance in the world.
    struct Placed {
        Drawn drawn{};
        MeshInstance3D instance{};
    };

    // How wide a point is as a share of the gap between the points around it, so the squares and circles of a flat grid close over its diagonals.
    static constexpr float kPointShare = 1.5F;

    // A point whose alpha times that of the cloud is below this draws nothing.
    static constexpr float kLeastAlpha = 0.5F;

    // The nodes in the world whose points the pool still holds, the only ones that rays and frustums meet, since a node may give its block up at any time between two frames.
    [[nodiscard]] auto getStanding() const {
        return std::views::filter(placed, [this](const Placed& one) { return nodes->getBlock(one.drawn.node) == one.drawn.block; });
    }

    // Leaves out the nodes that gave their blocks up since the plan that picked them, which only a view that no plan saw meets.
    void dropDeparted(const PointCloudKit3D& kit);

    // Makes the materials that the textures of the pool lack.
    void makeMaterials(const PointCloudKit3D& kit, const PointCloud3D::Options& options);
    void place(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options);
    [[nodiscard]] MeshInstance3D add(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options, const Drawn& drawn) const;
    void writeTable(const Drawn& drawn);

    [[nodiscard]] const PointOctree3D::Node& getNode(const Drawn& drawn) const noexcept;
    [[nodiscard]] static math::Mat4 getCube(const PointOctree3D::Node& node, const math::Mat4& transform) noexcept;
    [[nodiscard]] math::Vec4 getCustomData(const Drawn& drawn, const PointCloud3D::Options& options) const noexcept;
    [[nodiscard]] static float getScale(const math::Mat4& transform) noexcept;

    // The gap to the points around a place in the cube of a node, in the space of the cloud, as the shader finds it.
    [[nodiscard]] float getGap(Drawn drawn, math::Vec3 place) const noexcept;

    std::uint64_t id = 0;
    std::shared_ptr<PointNodes3D> nodes;
    float pixelSpacing = 0.0F;
    bool castsShadows = false;

    // The nodes of the last plan and those of the one that runs, sorted by their place in the octree.
    std::vector<Drawn> shown;
    std::vector<Drawn> next;
    std::uint64_t departures = 0;
    bool nodesChanged = false;

    std::vector<Placed> placed;
    std::vector<Placed> kept;

    // The instances of the nodes of the data before, which leave the world the next time the body shows.
    std::vector<MeshInstance3D> replaced;
    std::shared_ptr<PointImage3D> table;

    // The material of each texture of the pool.
    std::vector<Material3D> materials;

    // Where and in which color the instances show.
    math::Mat4 transform = math::Mat4::identity();
    math::Color color = math::Color::white();
};

} // namespace haylen::graphics3d
