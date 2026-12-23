#include "3d/graphics/PathPace3D.hpp"

#include <algorithm>

namespace haylen::graphics3d {

void PathPace3D::addFrame(const std::optional<gpu::Device::GpuFrameTime>& time, double interval, double budget) noexcept {
    if (!time) {
        if (lateFrames > 0) {
            --lateFrames;
        } else if (interval > 0.0) {
            follow(interval / (budget * kIntervalSlack));
        }

        return;
    }

    if (time->frame == heardFrame) {
        return;
    }

    // The device that replaces a lost one counts its frames from the start.
    if (time->frame < heardFrame) {
        staleFrame = 0;
    }

    heardFrame = time->frame;
    if (heardFrame > staleFrame) {
        follow(time->seconds / budget);
    }
}

void PathPace3D::follow(double load) noexcept {
    const int next = std::clamp(load > 1.0 ? paths / 2 : paths + paths / 4, kFewestPaths, kMostPaths);
    if (next == paths) {
        return;
    }

    paths = next;
    staleFrame = heardFrame + kLateFrames;
    lateFrames = kLateFrames;
}

} // namespace haylen::graphics3d
