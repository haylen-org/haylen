#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/SkinPoses.hpp"

namespace haylen::tools::model {

// Tells whether a person would see a mesh give way to one of its levels of detail at a size on the screen: it draws both small from several sides, with their colors and with their shape under three lights, since the light of an app comes from anywhere, at rest and in the poses of its skin, and compares the pixels. A part that vanishes, a color that comes through another one and a moved outline all count by the pixels that they change.
class LevelPreview final {
  public:
    // Keeps the mesh, its triangles by submesh and its poses, which outlive it.
    LevelPreview(const graphics3d::MeshData3D& data, const std::vector<std::vector<std::uint32_t>>& triangles, const std::vector<SkinPoses::Pose>& poses);

    // Whether the triangles of a level look like those of the mesh once the sphere of the mesh covers this many pixels.
    [[nodiscard]] bool hides(const std::vector<std::vector<std::uint32_t>>& level, float pixels);

  private:
    // The samples along each side of a pixel.
    static constexpr int kSamples = 3;

    // The most pixels across an image, past which a level counts as one that shows, since its images would take longer to compare than the level is worth.
    static constexpr int kMostPixels = 720;

    // A pixel counts as changed by 0.12 of the steps that the eye sees, about 30 of the 255 of a screen, the least that stands out in a spot of one pixel. The pixels that may change so are 2.5 percent of those of the mesh, what the outline of a model of 160 pixels gives when it moves by half a pixel, as it does in every frame of a model that moves. A color or a part that goes missing changes many times that.
    static constexpr float kVisibleChange = 0.12F;
    static constexpr float kChangedShare = 0.025F;

    // The right, up and forward axes of a view.
    using View = std::array<math::Vec3, 3>;
    [[nodiscard]] static std::array<View, 6> makeViews();

    // The color of a place of the surface, and how bright each of the lights leaves it.
    struct Shade {
        math::Vec3 color;
        math::Vec3 lights;
    };

    // An image without a background, whose samples that no triangle covers hold no light and no cover.
    struct Image {
        std::vector<math::Vec3> colors;
        std::vector<math::Vec3> lights;
        std::vector<float> cover;
    };

    // The mesh at rest or in a pose, with the middle of the sphere around it. A pose shows at the scale of the mesh at rest.
    struct Shape {
        std::span<const math::Vec3> positions;
        std::span<const math::Vec3> normals;
        math::Vec3 center;
    };

    [[nodiscard]] static bool looksAlike(const Image& before, const Image& after);
    [[nodiscard]] Image draw(const std::vector<std::vector<std::uint32_t>>& parts, const Shape& shape, const View& view, int side) const;
    void drawTriangle(const Shape& shape, const std::array<std::uint32_t, 3>& corners, math::Vec3 tint, const View& view, int samples, std::vector<float>& depths, std::vector<Shade>& shades) const;

    // A color that tells the submeshes apart, whose materials the mesh does not know.
    [[nodiscard]] static math::Vec3 getTint(std::size_t part) noexcept;

    const graphics3d::MeshData3D& mesh;
    const std::vector<std::vector<std::uint32_t>>& whole;

    std::vector<Shape> shapes;

    // The images of every shape of the mesh from every side at the sizes that a level was compared at.
    std::map<int, std::vector<Image>> images;
    float radius = 1.0F;
};

} // namespace haylen::tools::model
