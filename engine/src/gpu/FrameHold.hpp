#pragma once

#include <utility>

#include "haylen/core/InplaceFunction.hpp"

namespace haylen::gpu {

// The release of a frame of a buffer of the platform that a device imported, which runs once when the hold ends: when the device lets go of the buffer after the GPU read it last, or at once when the import fails before the device keeps the hold. A release never throws, since the producers hand theirs through the guard of their boundary.
class FrameHold final {
  public:
    FrameHold() noexcept = default;

    explicit FrameHold(core::InplaceFunction<void()>&& value) noexcept : release(std::move(value)) {}

    FrameHold(FrameHold&& other) noexcept : release(std::move(other.release)) {}

    FrameHold& operator=(FrameHold&& other) noexcept {
        if (this != &other) {
            end();
            release = std::move(other.release);
        }

        return *this;
    }

    FrameHold(const FrameHold&) = delete;
    FrameHold& operator=(const FrameHold&) = delete;

    ~FrameHold() {
        end();
    }

    // Runs the release now, once, and leaves the hold empty.
    void end() noexcept {
        if (release.isEmpty()) {
            return;
        }

        core::InplaceFunction<void()> ending = std::move(release);
        ending();
    }

  private:
    core::InplaceFunction<void()> release;
};

} // namespace haylen::gpu
