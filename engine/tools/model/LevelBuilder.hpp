#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/LevelPreview.hpp"
#include "model/SkinPoses.hpp"

namespace haylen::tools::model {

// Finds the levels of detail that a mesh gains, by its geometry alone. It goes down the sizes that the mesh takes on the screen and gives it, at each one where its triangles got too small, the simplest shape that a person cannot tell from the mesh there, as `LevelPreview` compares them. The levels end at a few dozen triangles or at a few pixels. A mesh of few triangles gains none.
class LevelBuilder final {
  public:
    struct Level {
        // How far the look of the level departs from that of the mesh, as a share of the diameter of the sphere of the mesh, which is a pixel at the largest size that the level hides at.
        float error = 0.0F;

        // The share of the narrower side of the view below which the level draws in a program that knows no errors.
        float screenSize = 0.0F;

        // The corners of the triangles of each submesh of the mesh, which name the vertices of the mesh.
        std::vector<std::vector<std::uint32_t>> parts;
    };

    LevelBuilder() = delete;

    // The poses bend a skinned mesh, and a level looks like the mesh in every one of them too.
    [[nodiscard]] static std::vector<Level> build(const graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses);

    // Adds the levels to the indices of the mesh. A submesh that a level leaves without triangles leaves the level.
    static void add(graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses);

  private:
    // The fewest triangles of a mesh that gains levels and of a level, and the most levels.
    static constexpr std::size_t kFewestTriangles = 400;
    static constexpr std::size_t kFewestLevelTriangles = 64;
    static constexpr std::size_t kMostLevels = 8;

    // The most of the triangles of the level before it that a level may keep and still be worth a change, and the share that every level tries to keep first.
    static constexpr float kLeastGain = 0.75F;
    static constexpr float kWantedShare = 0.5F;

    // The fewest pixels across a mesh that a level is worth a change at, how much smaller the next size is where every level shows, and how much larger the sizes are that a level which hides tries as well, for a quality that asks for larger triangles.
    static constexpr float kFewestPixels = 12.0F;
    static constexpr float kNextSize = 0.8F;
    static constexpr float kLargerSize = 1.41F;
    static constexpr int kLargerSizes = 2;

    // The part of the surface that may show another place of its texture in a level, and the points of the surface that tell.
    static constexpr float kMovedTextureShare = 0.02F;
    static constexpr std::size_t kSamples = 4096;

    // A clip and morph targets move the vertices apart from the shapes that the levels are compared in, so a level hides in twice as many pixels there.
    static constexpr float kDeformationMargin = 2.0F;

    // The height of the view and the pixels of a triangle that `screenSize` stands for.
    static constexpr float kViewPixels = 1080.0F;
    static constexpr float kTrianglePixels = 8.0F;
    static constexpr float kCircleShare = 0.785F;

    // The triangles of the mesh or of a level, with the submesh of each, and a tree over them.
    struct Shape {
        std::vector<std::uint32_t> corners;
        std::vector<std::uint32_t> parts;
        spatial3d::MeshBvh3D tree;
    };

    // A point of the surface with the direction that its triangle faces.
    struct Sample {
        math::Vec3 point;
        math::Vec3 normal;
    };

    // What a ray meets first: the submesh and the coordinates of its textures, with how fast they run along the surface.
    struct Look {
        std::uint32_t part = 0;
        math::Vec2 uv;
        float uvPerMeter = 0.0F;
    };

    // The mesh as the simplification reads it: its corners by submesh, where the vertices that hold the same values are one, the attributes that keep its look with their weights, the vertices that stay in place, its own shape and the points that its look is compared at.
    struct Surface {
        std::vector<std::vector<std::uint32_t>> parts;
        std::vector<float> attributes;
        std::vector<float> weights;
        std::vector<unsigned char> locks;
        Shape shape;
        std::vector<Sample> samples;
        float size = 0.0F;
        bool deforms = false;
    };

    [[nodiscard]] static Surface read(const graphics3d::MeshData3D& mesh, const std::vector<SkinPoses::Pose>& poses);
    [[nodiscard]] static std::vector<std::uint32_t> joinEqualVertices(const graphics3d::MeshData3D& mesh);
    [[nodiscard]] static bool morphs(const graphics3d::MeshData3D& mesh, std::size_t vertex);
    static void lockVertices(const graphics3d::MeshData3D& mesh, Surface& surface);
    [[nodiscard]] static bool hasSameLook(const graphics3d::MeshData3D& mesh, std::size_t vertex, std::size_t other);
    [[nodiscard]] static std::vector<Sample> placeSamples(const Shape& shape);
    [[nodiscard]] static std::vector<std::vector<std::uint32_t>> simplify(const graphics3d::MeshData3D& mesh, const Surface& surface, float share);

    // The size in pixels across the mesh at which the triangles of a level get smaller than the quality asks for.
    [[nodiscard]] static float getCrowdedSize(std::size_t triangles) noexcept;

    // The largest size, from the given one on, at which a level hides, or nothing for one that shows at that size.
    [[nodiscard]] static std::optional<float> findHiddenSize(const graphics3d::MeshData3D& mesh, const Surface& surface, LevelPreview& preview, const std::vector<std::vector<std::uint32_t>>& level, float pixels);

    // The part of the samples whose textures show another place in the level, whose surface may lie a distance away.
    [[nodiscard]] static float findMovedTextures(const graphics3d::MeshData3D& mesh, const Surface& surface, const Shape& level, float distance);
    [[nodiscard]] static std::optional<Look> look(const graphics3d::MeshData3D& mesh, const Shape& shape, const Sample& sample, float distance);
    [[nodiscard]] static Shape makeShape(const graphics3d::MeshData3D& mesh, const std::vector<std::vector<std::uint32_t>>& parts);
    [[nodiscard]] static std::size_t countTriangles(const std::vector<std::vector<std::uint32_t>>& parts) noexcept;
};

} // namespace haylen::tools::model
