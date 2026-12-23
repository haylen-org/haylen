#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;

} // namespace haylen::graphics

namespace haylen::graphics3d {

class Renderer3D;

// The world as a `Water3D` mirrors it, one image that each view of a frame draws anew right before it shows, so any number of views share its memory. A view that the image already covers, such as a scope drawn over the view of the player, reads it as it is.
class WaterMirror3D final {
  public:
    // The most views of a frame that see the world mirrored, and the rows of the shader for each one.
    static constexpr std::size_t kMaxViews = 4;
    static constexpr std::size_t kRows = 5;

    WaterMirror3D(graphics::Device& graphicsDevice, graphics::FrameComposer& frameComposer) noexcept : device(graphicsDevice), composer(frameComposer) {}

    // What a view draws of the mirrored world: the height of the still water, how far under it the view starts, the share of the size of the view, the layers it shows and the water, which never covers its own reflection.
    struct Scene {
        float level = 0.0F;
        float depth = 0.0F;
        float scale = 1.0F;
        std::uint32_t layers = 0;
        const Material3D& water;
    };

    // Starts the views of a frame over.
    void begin() noexcept;

    // Draws the mirrored world of a view whose camera stands above the water.
    void draw(Renderer3D& renderer, const RenderWorld3D::View& view, const Scene& scene);

    // The image, which is empty before the first view, and the views of the frame with their rows: the number of the view with the exposure of the image, the three rows that take a point of the world to its place in the image, and the part of the image that the view covers.
    [[nodiscard]] const graphics::RenderTarget& getTarget() const noexcept {
        return target;
    }
    [[nodiscard]] std::size_t getViews() const noexcept {
        return views;
    }
    [[nodiscard]] std::span<const float> getRows() const noexcept {
        return rows;
    }

  private:
    // Whether the image holds the mirrored world from the eye of a camera, with its layers and its clip planes, out to the edges and the far plane of its view.
    [[nodiscard]] bool covers(const Camera3D& mirrored, math::Vec2 size) const;

    // Makes the image as large as the largest view of the frame before, or as this one.
    void fit(math::Vec2 size);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    graphics::RenderTarget target;
    std::array<float, kMaxViews * kRows * 4> rows{};
    math::Vec3 drawnEye{};
    std::uint32_t drawnLayers = 0;
    std::vector<math::Plane3D> drawnPlanes{};
    ClipPlanes3D::Mode drawnClipMode = ClipPlanes3D::Mode::Union;
    float drawnDistance = 0.0F;
    math::Vec2 largest{};
    math::Vec2 needed{};
    std::size_t views = 0;
};

} // namespace haylen::graphics3d
