#pragma once

#include <chrono>

#include "gpu/metal/WindowLayer.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::metal {

// How long the layer of a window held its drawables back since it handed one out in time. A layer without a free drawable hands one out late instead of none, so the length of the wait tells of it, and each wait counts as the limit of the layer, whatever stopped the process meanwhile.
class DrawableWaits final {
  public:
    // Counts the wait for a drawable, with whether nothing but the layer can have caused a long one, since a GPU that is only slow and a window that shows on no display hold the drawables of the layer as well.
    void count(std::chrono::steady_clock::duration wait, bool layerAlone) noexcept {
        if (wait < WindowLayer::kLimit) {
            held = {};
        } else if (layerAlone) {
            held += WindowLayer::kLimit;
        }
    }

    // Whether the layer held its drawables back for the limit of a silent GPU, as one does whose drawables the system never gives back.
    [[nodiscard]] bool isWithheld() const noexcept {
        return held >= gpu::Device::kSilenceLimit;
    }

  private:
    std::chrono::steady_clock::duration held{};
};

} // namespace haylen::gpu::metal
