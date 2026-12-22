#pragma once

#import <CompositorServices/CompositorServices.h>

#include <cstdint>

#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu::compositor {

// What the runtime of visionOS needs of Metal for the drawables of the compositor, whose textures the device of the app draws into: their sizes and the present that the compositor waits for.
class Drawables final {
  public:
    struct Size {
        int width = 0;
        int height = 0;
    };

    // The size of an `id<MTLTexture>`.
    [[nodiscard]] static Size getTextureSize(std::uint64_t texture) noexcept;

    // The size of the screen that an `id<MTLRasterizationRateMap>` covers, which passes into its textures draw in.
    [[nodiscard]] static Size getScreenSize(std::uint64_t rateMap) noexcept;

    // Whether the device of the handles is the device that the compositor draws with.
    [[nodiscard]] static bool isDeviceOf(const NativeHandles& handles, cp_layer_renderer_t renderer) noexcept;

    // Presents the drawable once the GPU finished what the frame drew into it, through a command buffer of the queue of the device that runs after the one of the frame.
    static void present(const NativeHandles& handles, cp_drawable_t drawable);
};

} // namespace haylen::gpu::compositor
