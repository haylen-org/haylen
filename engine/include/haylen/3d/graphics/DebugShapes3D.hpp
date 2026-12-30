#pragma once

#include <limits>
#include <memory>
#include <string_view>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/spatial/AabbTree3D.hpp"
#include "haylen/3d/spatial/Bvh3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/3d/spatial/Octree3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Draws the objects of 3D with the lines of a debug drawing: the reach of a light, the view of a camera, the bounds of an instance, the bones of a pose, the path of an animation, the normals of a mesh and the boxes of a spatial tree.
class DebugShapes3D final {
  public:
    DebugShapes3D() = delete;

    // What the view of a camera draws: the width of the view against its height and the meters that it reaches, up to the far plane of the camera.
    struct CameraReach {
        float aspect = 16.0F / 9.0F;
        float distance = 100.0F;
    };

    // The path of a target of a clip: the matrix that takes it into the world, the count of points at even times of the clip, two or more, and the skeleton whose bone the target names, or none for a track of the position of a node.
    struct PathOptions {
        math::Mat4 transform = math::Mat4::identity();
        int points = 64;
        std::shared_ptr<const animation3d::Skeleton3D> skeleton{};
    };

    // The boxes of a tree: the matrix that takes them into the world, such as that of the mesh of a `MeshBvh3D`, and the deepest level that draws.
    struct TreeOptions {
        math::Mat4 transform = math::Mat4::identity();
        int maxDepth = std::numeric_limits<int>::max();
    };

    // The disk and the rays of a sun, the sphere that a point light reaches, the cone of a spot light, the rectangle of an area light with the way it shines and a small mark for the lights that light every side. The options are those that a render world holds, whose direction and width axis have a length of one.
    static void drawLight(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style);

    // The space that a camera sees from its near plane to its far plane or its reach, whichever is nearer. A reach that ends before the near plane draws nothing. Throws as `Camera3D::getProjectionMatrix` does.
    static void drawCamera(DebugDraw3D& target, const Camera3D& camera, const CameraReach& reach, math::Color color, const DebugDraw3D::Style& style);

    // The box of the mesh of an instance as its transform places it, or the sphere that holds a skinned or morphed mesh, a cloud of splats or every copy of a batch.
    static void drawBounds(DebugDraw3D& target, const RenderWorld3D& world, MeshInstance3D instance, math::Color color, const DebugDraw3D::Style& style);

    // A line from each bone to its parent, as of the last `Pose3D::computeModelMatrices`, and the axes of each bone, whose length is a fifth of the way to its parent. The matrix takes the space of the skeleton into the world.
    static void drawSkeleton(DebugDraw3D& target, const animation3d::Pose3D& pose, const math::Mat4& transform, math::Color color, const DebugDraw3D::Style& style);

    // The name of each bone of a pose at its joint.
    static void drawBoneNames(DebugDraw3D& target, const animation3d::Pose3D& pose, const math::Mat4& transform, math::Color color, const DebugDraw3D::LabelStyle& style);

    // The path that a target of a clip travels from its start to its end. Throws `std::invalid_argument` for fewer than two points, a target without a track of its position and a skeleton without a bone of the name.
    static void drawPath(DebugDraw3D& target, const std::shared_ptr<const animation3d::Clip3D>& clip, std::string_view name, const PathOptions& options, math::Color color, const DebugDraw3D::Style& style);

    // A line of the length in meters along the normal or the tangent of each vertex of a mesh as the matrix places it, without the bend of a skin. Throws `std::invalid_argument` for a mesh that keeps no data or lacks what it draws, and for a matrix that scales an axis to zero.
    static void drawNormals(DebugDraw3D& target, const Mesh3D& mesh, const math::Mat4& transform, float length, math::Color color, const DebugDraw3D::Style& style);
    static void drawTangents(DebugDraw3D& target, const Mesh3D& mesh, const math::Mat4& transform, float length, math::Color color, const DebugDraw3D::Style& style);

    // The boxes of the nodes of a tree, fainter with each level below the root: the cells of an octree and the boxes that hold the entries or triangles of the others.
    static void drawTree(DebugDraw3D& target, const spatial3d::Octree3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style);
    static void drawTree(DebugDraw3D& target, const spatial3d::Bvh3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style);
    static void drawTree(DebugDraw3D& target, const spatial3d::MeshBvh3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style);
    static void drawTree(DebugDraw3D& target, const spatial3d::AabbTree3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style);

  private:
    // The meters of the mark of a light without a size of its own and of the arrow that shows where a light shines.
    static constexpr float kLightMark = 0.25F;
    static constexpr float kLightArrow = 1.0F;

    // The length of the axes of a bone against the way to its parent, and of those of a bone without a parent in meters.
    static constexpr float kBoneAxes = 0.2F;
    static constexpr float kRootAxes = 0.1F;

    // The part of its opacity that a tree loses with each level, and the least that it keeps.
    static constexpr float kLevelFade = 0.12F;
    static constexpr float kLeastOpacity = 0.25F;

    static void drawSun(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style);
    static void drawSpot(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style);
    static void drawRectangle(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style);
    static void drawDisk(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style);

    // The data that a mesh keeps for the lines of its vertices, whose name the message of a mesh without it takes.
    [[nodiscard]] static std::shared_ptr<const Mesh3D::KeptData> getData(const Mesh3D& mesh, std::string_view lines);

    // A line along a direction of any length, or none for a vertex of a degenerate triangle, whose direction has no length.
    static void drawDirection(DebugDraw3D& target, math::Vec3 from, math::Vec3 direction, float length, math::Color color, const DebugDraw3D::Style& style);

    template <typename Tree> static void drawNodes(DebugDraw3D& target, const Tree& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style);
};

} // namespace haylen::graphics3d
