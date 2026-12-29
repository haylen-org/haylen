#pragma once

#include <chrono>

namespace haylen::gpu::metal {

// What the runtime of Apple platforms asks of the `CAMetalLayer` of its window without naming Metal, whose layer hands out a few drawables and takes each one back once the display let go of it. The system may never give back the ones of frames that failed, and the layer then hands out what it has left only after its limit of a second.
class WindowLayer final {
  public:
    // A wait for a drawable from which on the layer counts as one that ran into its limit, a little under the second that it takes.
    static constexpr std::chrono::milliseconds kLimit{900};

    // Whether the layer still has every drawable but the one that the display may show. It asks for that many at once and gives them back unshown, so a layer that lost one holds the caller for its limit.
    [[nodiscard]] static bool offersDrawables(void* layer);
};

} // namespace haylen::gpu::metal
