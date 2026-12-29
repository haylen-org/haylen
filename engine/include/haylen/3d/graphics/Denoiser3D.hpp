#pragma once

#include <memory>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Takes the noise out of an image that an effect of the screen measured with few samples in each pixel, such as its ambient occlusion, its contact shadows or its reflections, for the effects of the engine and of plugins alike. Its temporal step blends each pixel with the history of the view, which follows the motion of the view and of its instances and holds only where the depth of the frame before shows the same surface, clipped to the spread of the values around the pixel, so the samples of many frames gather while nothing moves and a surface that changes takes its new values at once. A history that starts gathers the plain average of its frames until that average weighs as much as the share of the history, so its first frame leaves nothing that must fade. While the view holds still, with the same camera, instances, materials and lights, the history gathers the plain average of its frames without a test or a clip, and once it gathered `ViewEffect3D::kNoiseFrames` frames in a row, which hold every pattern of the noise of the effect once, the slot keeps that result while the view holds still, so a still view converges into an image that stays. Its spatial step blurs the result over steps of 1, 2, 4 and 8 pixels across surfaces of one depth and one facing only, so it never bleeds across edges. A view without motion takes only the spatial step. Each slot of a view keeps images of its own, which keep their size while the view does.
class Denoiser3D final {
  public:
    // The share of the history that a pixel keeps in each frame where its history holds, from 0, which keeps none, up to 0.98, the passes of the spatial step, from 0 to 4, and whether the spatial step narrows with the roughness of each surface, which keeps the reflection of a mirror sharp.
    struct Options {
        float history = 0.9F;
        int spatialPasses = 2;
        bool followsRoughness = false;

        // Throws `std::invalid_argument` for a share of the history outside 0 to 0.98 and passes outside 0 to 4.
        void check() const;
    };

    // An image of the size of the view that `upsample` writes, with its format, the channels it takes, which keeps the others, and the value that it takes where no surface drew.
    struct Target {
        gpu::Device::Image image{};
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
        float empty = 0.0F;

        // How a pass that writes some channels finds the others: as they are, or at 1 where nothing wrote the image in this frame.
        gpu::Device::Load load = gpu::Device::Load::Keep;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses and for a format that the device does not draw into and filter.
    Denoiser3D(graphics::Device& device, gpu::Device::PixelFormat format, const Options& options);
    ~Denoiser3D();

    Denoiser3D(const Denoiser3D&) = delete;
    Denoiser3D& operator=(const Denoiser3D&) = delete;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Takes the options, and starts the history of every slot over as `restart` does.
    void setOptions(const Options& value);

    // Makes the next frame of every slot take its history as after a change of the view, which an effect calls when its own settings change, so a view that holds still gathers the frames of the new settings alone.
    void restart() noexcept;

    // Whether the slot of the view keeps the result of its frame before in this frame, which it does once the view held still for `ViewEffect3D::kNoiseFrames` frames in a row that the slot gathered, so the effect may skip measuring the frame.
    [[nodiscard]] bool keeps(const ViewEffect3D::Surfaces& surfaces) const noexcept;

    // Denoises an image of the format of the denoiser that covers the view of the surfaces at its size or at a share of it, `width` by `height` pixels, and returns the image that holds the result, which stays until the denoiser takes the next frame of the same slot of a view.
    [[nodiscard]] gpu::Device::Image denoise(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image noisy, int width, int height);

    // Brings an image that covers the view at a share of its size, `width` by `height` pixels, such as the one that `denoise` returned, to the size of the view in every pixel of the target. Each pixel takes the values of its own surface, so nothing bleeds across the edges of surfaces.
    void upsample(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image image, int width, int height, const Target& target);

    // Whether the history of the slot of a view still gathers samples, which it does until the slot keeps its result.
    [[nodiscard]] bool isSettling(const ViewEffect3D::Surfaces& surfaces) const noexcept;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
