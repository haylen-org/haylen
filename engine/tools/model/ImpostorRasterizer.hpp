#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "3d/graphics/ImpostorViews3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/ModelSurfaces.hpp"

namespace haylen::tools::model {

// Draws the views of a model for its impostor on the processor, along parallel rays, with several samples in each pixel. Each thread of a bake holds one of its own.
class ImpostorRasterizer final {
  public:
    // A pixel of a view: the share of its samples that the model covers, and the average of what they show with their height toward the view, from -1 at the back of the sphere of the impostor to 1 at its front. A pixel without a sample holds what the closest ones show, so no filter mixes the background in.
    struct Pixel {
        float coverage = 0.0F;
        float height = 0.0F;
        ModelSurfaces::Look look{};
    };

    // Draws square views of `viewSize` pixels that hold the sphere of `sphereRadius` around the middle of the box of the model. The model outlives the rasterizer.
    ImpostorRasterizer(const ModelSurfaces& shown, std::size_t viewSize, float sphereRadius);

    // The pixels of a view in rows from the top, which hold until the next view.
    [[nodiscard]] std::span<const Pixel> draw(const graphics3d::ImpostorViews3D::Frame& frame);

  private:
    // The samples along each side of a pixel.
    static constexpr std::size_t kSamples = 4;

    // The share of the thresholds that each sample of a pixel takes for a surface that lets light through, in an order that spreads the samples such a surface covers.
    static constexpr std::array<float, kSamples * kSamples> kThresholds{0.03125F, 0.53125F, 0.15625F, 0.65625F, 0.78125F, 0.28125F, 0.90625F, 0.40625F, 0.21875F, 0.71875F, 0.09375F, 0.59375F, 0.96875F, 0.46875F, 0.84375F, 0.34375F};

    static constexpr float kEmpty = std::numeric_limits<float>::lowest();

    // The nearest surface of a sample, whose height is `kEmpty` without one.
    struct Sample {
        float height = kEmpty;
        ModelSurfaces::Point point{};
    };

    // A corner of a triangle in samples from the top left corner of the view, with its height.
    struct Corner {
        double x = 0.0;
        double y = 0.0;
        float height = 0.0F;
    };

    [[nodiscard]] Corner project(const graphics3d::ImpostorViews3D::Frame& frame, math::Vec3 position) const noexcept;
    void drawTriangle(const graphics3d::ImpostorViews3D::Frame& frame, std::size_t index);
    void resolve(const graphics3d::ImpostorViews3D::Frame& frame);

    // Fills the pixels without a sample from the smaller levels of the view, each the average of the pixels that hold one.
    void fill(const graphics3d::ImpostorViews3D::Frame& frame);
    static void add(Pixel& sum, const Pixel& pixel) noexcept;

    // The average of what `count` pixels or samples show, whose normals face the view where they cancel each other out.
    [[nodiscard]] static Pixel average(const Pixel& sum, float count, const graphics3d::ImpostorViews3D::Frame& frame) noexcept;

    const ModelSurfaces& model;
    std::size_t size = 0;
    float radius = 1.0F;
    std::vector<Sample> samples;

    // The view and the smaller levels that fill it, each half the size of the one before it.
    std::vector<std::vector<Pixel>> levels;
};

} // namespace haylen::tools::model
