#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/EffectImages3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Parameters3D;

// A way to smooth the edges of a 3D view after the view drew its light and its samples resolved, before its light reaches its destination, such as a filter that finds the edges of one frame or a method that gathers samples over frames. Views take a method by the name of `Camera3D::antialiasing`, which it took with `Renderer3D::addAntialiasing`, the built-in ones the same way as those of plugins, and every later step of the view, its exposure, the history of its effects and its output, reads the light that the method returns. A method that gathers samples over frames asks the view to offset its samples by a jitter of its own in every frame, and to draw the motion of each pixel into the G-buffer of the view. Every method runs on the frame thread.
class Antialiasing3D {
  public:
    using Support = ViewEffect3D::Support;

    // What a method reads of a view beyond its light: the motion of each pixel since the frame before, with the depth image of the view, an offset of its samples in every frame, the reactive mask of the view and the colors of the view once its output drew them. A method that answers `upscales` takes the light of a view smaller than its area to the size of the area, where the camera asks for it with the upscaling `Temporal`, and smooths the light at the size of the view for every other camera.
    struct Needs {
        bool motion = false;
        bool jitter = false;
        bool reactive = false;
        bool color = false;
        bool upscales = false;
    };

    // What a method reads of a view: the devices it draws with, the shader packages of 3D of the app, the camera, the tier of the renderer, the slot of the view, which keeps its number while the view draws in later frames, the images that the view keeps for the method from frame to frame, the count of the frames that the slot drew before this one, from 0 in its first frame, which the jitter follows, the eyes of the view, one, or two for a view of two eyes, whose images are arrays of two layers, one for each eye, which the method draws in passes of two views, where the matrices of each eye hold the jitter of the frame and its `reconstruction` turns a depth of its depth image into a distance along the eye, the size of each eye in pixels, the size of the light that the method returns, which is the size of the area for a view that the method upscales and the size of the view for every other one, and the format of the light, whether that light is compressed as x / (1 + x), as in a view of 8 bits, the image of the light of the view, one sample of light times the exposure in each pixel, premultiplied by its alpha, and an image of the size of the output and the format of the light that the method may write its result into. A view whose camera clears only its depth holds in `additive` the light that its blended surfaces and effects add to what lies behind the view where it has some, as `PostEffect3D::Frame` describes it, with `additiveOutput` for its result, which the method smooths as it smooths the light, and both are empty in every other view. Where the method asked for them, the depth image of the G-buffer with the depth it holds where no surface drew, and the motion image, which holds in each pixel the distance in pixels it moved since the frame before, current minus previous, in its red and green channels, without the jitter of either frame. The jitter of the frame and of the frame before are the offsets in pixels, right and down, that the method asked for, `history` is false in the first frame of a slot, after the output changed its size, after a cut of its camera and after a frame that another method smoothed, when the frames before show something else, while a view that the method upscales may change its own size from frame to frame within one history, and `stillFrames` counts the frames in a row whose light changed only by the jitter: they drew the same camera, instances, surfaces and lights, and the effects of the view kept their results, so a method may gather them as one image. The exposure is the exposure of the camera, which the light already carries, `pixelsPerPoint` counts the pixels of the view in a point of the screen, and where the camera adapts its exposure, `autoExposure` is the image of one texel whose red channel holds in stops the automatic exposure that the output applied over it in the frame before, once a frame measured it. Where the method asked for them, the reactive mask holds in its red channel how much the blended surfaces whose materials write it cover each pixel in front of the opaque surfaces, from 0 to 1, which the view drew with its surfaces, and `color` is the image of the colors of the view as it lands them on a clear destination of the size of its area, encoded for the display and before any canvas or GUI draws over it, which the view writes once its output drew, after `render` returned, and keeps until the slot draws again, as the frame generation of a GPU vendor reads it with the frame that the presenter presents. The tile places the view in the image it draws a part of, as each tile of a capture does, where the frame counts the frames of the tile so every tile draws the same sequence of noise and jitter. The parameters are those of the scene, which `Renderer3D::setParameters` sets, while the camera holds those of the view.
    struct Frame {
        graphics::Device& device;
        graphics::FrameComposer& composer;
        const Shaders3D& shaders;
        const Camera3D& camera;
        Tier3D tier = Tier3D::Modern;
        std::size_t view = 0;
        EffectImages3D images;
        std::uint64_t frame = 0;
        std::span<const ViewEffect3D::Eye> eyes;
        int width = 1;
        int height = 1;
        int outputWidth = 1;
        int outputHeight = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        bool compresses = false;
        gpu::Device::Image light{};
        gpu::Device::Image output{};
        gpu::Device::Image additive{};
        gpu::Device::Image additiveOutput{};
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        gpu::Device::Image motion{};
        math::Vec2 jitter{};
        math::Vec2 previousJitter{};
        bool history = false;
        std::uint64_t stillFrames = 0;
        float exposure = 1.0F;
        float pixelsPerPoint = 1.0F;
        gpu::Device::Image autoExposure{};
        gpu::Device::Image reactive{};
        gpu::Device::Image color{};
        ViewTile3D tile{};
        const Parameters3D& parameters;

        // The count of the views of the passes of the method, one for each eye.
        [[nodiscard]] int getViews() const noexcept {
            return static_cast<int>(eyes.size());
        }

        // Whether the method takes the light of the view to a larger size.
        [[nodiscard]] bool upscales() const noexcept {
            return outputWidth != width || outputHeight != height;
        }
    };

    // The image that holds the smooth light of the view, the output of the frame or an image of the method that stays as it is until the method runs again for the slot, the image that holds the smooth added light in a view that has it, and whether the light still changes in a view that holds still, such as while samples gather over frames, so an app that redraws on change keeps drawing. A method that jitters and stops settling while the view holds still shows the result it kept in the frames that follow while the view holds still, which the renderer draws without jitter.
    struct Result {
        gpu::Device::Image light{};
        gpu::Device::Image additive{};
        bool settling = false;
    };

    Antialiasing3D() = default;
    Antialiasing3D(const Antialiasing3D&) = delete;
    Antialiasing3D& operator=(const Antialiasing3D&) = delete;
    virtual ~Antialiasing3D() = default;

    // How the method runs on a device of the tier with the capabilities, which the renderer logs once when the method does not run as itself, and what it reads of a view there.
    [[nodiscard]] virtual Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;
    [[nodiscard]] virtual Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;

    // The offset of the samples of the view in the frame, in pixels right and down, within half a pixel of the center, which a method that asks for a jitter changes from frame to frame. The enlargement counts the pixels of the output in a pixel of the view along a side, 1 for a view that the method does not upscale, which needs more offsets to reach every pixel of a larger output.
    [[nodiscard]] virtual math::Vec2 getJitter(std::uint64_t frame, float enlargement) const = 0;

    // Smooths the light of the view and returns the image that holds the result.
    virtual Result render(const Frame& frame) = 0;

    // The sentences that say how the method draws in the tiles of a capture, where it reads at most `reach` pixels away from a pixel, such as a reach that it cuts there, or none where it draws there as it draws a whole view.
    [[nodiscard]] virtual std::vector<std::string> getTileChanges(int reach) const = 0;
};

} // namespace haylen::graphics3d
