#include "gpu/metal/FrameFence.hpp"

#import <Metal/Metal.h>

#include <algorithm>

#include "gpu/GpuWait.hpp"

namespace haylen::gpu::metal {

void FrameFence::finish(std::uint64_t frame) {
    {
        const std::scoped_lock lock(mutex);
        finished = std::max(finished, frame);
    }

    changed.notify_all();
}

std::uint64_t FrameFence::getFinished() const {
    const std::scoped_lock lock(mutex);
    return finished;
}

bool FrameFence::wait(std::uint64_t frame) {
    std::unique_lock lock(mutex);
    // clang-format off
    const auto waitSlice = [&](std::chrono::milliseconds slice) {
        return changed.wait_for(lock, slice, [&] { return finished >= frame; });
    };
    // clang-format on
    while (!silent && !GpuWait().until(waitSlice)) {
        silent = !isCapturing();
    }

    return finished >= frame;
}

bool FrameFence::isCapturing() {
    return MTLCaptureManager.sharedCaptureManager.isCapturing;
}

} // namespace haylen::gpu::metal
