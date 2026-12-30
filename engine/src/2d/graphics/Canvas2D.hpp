#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "2d/graphics/BlurDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::graphics2d {

// One canvas of a frame, with the ranges of the draw items, commands, lights, occluder edges and metaballs that belong to it.
struct Canvas2D {
    using Kind = Renderer2D::CanvasKind;

    struct Part {
        math::Vec2 pass{};
        math::Rect2D pixels{};
    };

    Kind kind = Kind::Screen;
    Renderer2D::CanvasOptions options{};
    graphics::RenderTarget target{};
    math::Vec2 viewSize{};
    math::Transform2D view{};

    // The part of its destination the canvas covers, from (0, 0) at the top-left to (1, 1) at the bottom-right.
    math::Rect2D frame{0.0F, 0.0F, 1.0F, 1.0F};

    // The flash of the camera of a world canvas, which covers the view as the canvas closes.
    math::Color flash = math::Color::transparent();

    // The capture the canvas renders into, counted from 1, or 0 for the screen.
    std::size_t capture = 0;

    // Whether the canvas belongs to a group, which renders with the canvas it draws over and is no entry of the frame composer.
    bool group = false;

    // The image of the group of the canvas, the pixel size of its pass with the part that the image holds when it holds less than the whole pass, and the radii in its pixels of the blurs of its filter: the blur of the group and the blur of its drop shadow, which takes the blur of the group too, where 0 blurs nothing, with the progressive blur of the group when its filter has one, whose largest radius is the blur of the group.
    std::size_t groupImage = 0;
    std::optional<Part> part{};
    float blurPixels = 0.0F;
    float shadowPixels = 0.0F;
    std::optional<BlurDraw2D> progressive{};

    // The entry of the canvas in the frame composer, for a canvas of no group.
    std::size_t entry = 0;

    // How many canvases of groups lie right before the canvas, the groups inside a group before that group, so their images render before the canvases that draw them.
    std::size_t groups = 0;

    // The image a canvas that is not composited draws into, its render target or its capture, which its draws cannot sample.
    const graphics::TextureResource* destination = nullptr;

    // Whether that image is a render target whose samples a pass loses once it ends, so nothing that ends the pass and keeps what it drew, such as a glass, draws there.
    bool losesSamples = false;
    std::size_t itemBegin = 0;
    std::size_t itemEnd = 0;
    std::size_t sceneBegin = 0;
    std::size_t sceneEnd = 0;

    // The commands of the distortion draws, which render into the distortion map of the canvas.
    std::size_t distortBegin = 0;
    std::size_t distortEnd = 0;
    bool distorted = false;

    // Whether a group of the canvas blends with what lies below it, which it reads from a copy of the image of the canvas.
    bool backdrop = false;

    // Whether the canvas holds glass draws, which read what its destination holds behind them.
    bool glass = false;

    // Whether every draw of a lit canvas takes the lights as its background does, so its scene draws without the surfaces and the light masks and layers of its pixels, which its lights skip, and whether a draw of such a canvas shines by itself, which its emission holds.
    bool uniformLighting = false;
    bool emits = false;
    std::size_t lightBegin = 0;
    std::size_t lightEnd = 0;
    std::size_t segmentBegin = 0;
    std::size_t segmentEnd = 0;
    std::size_t metaballBegin = 0;
    std::size_t metaballEnd = 0;
    std::size_t litIndex = 0;

    // The first of the shades of the post-processing materials, and the post target that holds the image the last material draws.
    std::size_t postShade = 0;
    std::size_t postImage = 0;

    // Returns the part of the destination that the area covers, both in the same coordinates, or nothing while the destination has no area, such as the screen before the first frame.
    [[nodiscard]] static math::Rect2D frameOf(const math::Rect2D& area, const math::Rect2D& destination) noexcept {
        const math::Vec2 size = destination.getSize();
        if (!(size.x > 0.0F && size.y > 0.0F)) {
            return {};
        }

        return {(area.x - destination.x) / size.x, (area.y - destination.y) / size.y, area.width / size.x, area.height / size.y};
    }

    // Returns the area of the world or of the design space the canvas shows.
    [[nodiscard]] math::Rect2D getWorldBounds() const noexcept {
        const math::Transform2D inverse = view.getInverse();
        const std::array<math::Vec2, 4> corners{inverse.apply(math::Vec2{}), inverse.apply(math::Vec2{viewSize.x, 0.0F}), inverse.apply(viewSize), inverse.apply(math::Vec2{0.0F, viewSize.y})};
        return math::Geometry2D::bounds(corners);
    }

    // Lit or post-processed canvases, and canvases with a group that blends with what lies below, render offscreen first and reach their destination through the composite pass.
    [[nodiscard]] bool isComposited() const noexcept {
        return backdrop || (kind != Kind::Screen && (options.ambientLight || options.postProcess));
    }

    // A group that blends with what lies below copies the image that it draws into, so it takes the images of a composite only for the distortion that it holds.
    [[nodiscard]] bool drawsThroughScene() const noexcept {
        return isComposited() && !(group && distortBegin == distortEnd);
    }
    [[nodiscard]] bool isLit() const noexcept {
        return kind != Kind::Screen && options.ambientLight.has_value();
    }
    [[nodiscard]] bool hasPostMaterials() const noexcept {
        return options.postProcess && !options.postProcess->materials.empty();
    }
    [[nodiscard]] bool hasBloom() const noexcept {
        return options.postProcess && options.postProcess->bloomStrength > 0.0F;
    }
    [[nodiscard]] bool hasProgressiveBlur() const noexcept {
        return options.postProcess && options.postProcess->blurMap && options.postProcess->blurMap->blurs();
    }
    [[nodiscard]] bool hasBlur() const noexcept {
        return options.postProcess && (options.postProcess->blur > 0.0F || hasProgressiveBlur());
    }

    // The format of the images that hold the colors of the canvas, its groups and its glass, half floats for a canvas of high dynamic range.
    [[nodiscard]] gpu::Device::PixelFormat getColorFormat() const noexcept {
        return options.highDynamicRange ? gpu::Device::PixelFormat::Rgba16Float : gpu::Device::PixelFormat::Rgba8;
    }

    // Bloom and blur work on the image of the first stage of the composite, which the second stage finishes.
    [[nodiscard]] bool isStaged() const noexcept {
        return hasBloom() || hasBlur();
    }
};

} // namespace haylen::graphics2d
