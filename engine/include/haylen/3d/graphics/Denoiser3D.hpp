#pragma once

#include <memory>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Takes the noise out of an image that an effect of the screen measured with few samples in each pixel, such as its ambient occlusion, its contact shadows or its reflections, for the effects of the engine and of plugins alike. Its temporal step blends each pixel with the history of the view, which follows the motion of the view and of its instances and holds only where the depth of the frame before shows the same surface, clipped to the spread of the values around the pixel, so the samples of many frames gather while nothing moves and a surface that changes takes its new values at once. A history that starts gathers the plain average of its frames until that average weighs as much as the share of the history, so a still view settles after the share over 1 minus the share frames and its first frame leaves nothing that must fade. Its spatial step blurs the result over steps of 1, 2, 4 and 8 pixels across surfaces of one depth and one facing only, so it never bleeds across edges. A view without motion takes only the spatial step. Each slot of a view keeps images of its own, which keep their size while the view does.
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

    // Throws `std::invalid_argument` for options that `Options::check` refuses and for a format that the device does not draw into and filter.
    Denoiser3D(graphics::Device& device, gpu::Device::PixelFormat format, const Options& options);
    ~Denoiser3D();

    Denoiser3D(const Denoiser3D&) = delete;
    Denoiser3D& operator=(const Denoiser3D&) = delete;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    // Denoises an image of the format of the denoiser that covers the view of the surfaces at its size or at a share of it, `width` by `height` pixels, and returns the image that holds the result, which stays until the denoiser takes the next frame of the same slot of a view.
    [[nodiscard]] gpu::Device::Image denoise(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image noisy, int width, int height);

    // Whether the history of the slot of a view still gathers samples, which it does in the frames after the view starts holding still until it holds the plain average of the share of the history over 1 minus the share frames, 9 for the default 0.9, which the history then weighs as much as the share keeps.
    [[nodiscard]] bool isSettling(const ViewEffect3D::Surfaces& surfaces) const noexcept;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
