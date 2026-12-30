#pragma once

#include <cstdint>

namespace haylen::audio {

// Follows the output of the system from the frames, since no system tells an app that its speakers went away or came back. An output counts as gone once its device stopped by itself, or asked for no sound for `kIdleSeconds` while it played, and then it is time to open it again every `kRetrySeconds`.
class OutputWatch final {
  public:
    // The seconds between two attempts to open an output that went away.
    static constexpr float kRetrySeconds = 2.0F;

    // The seconds of frames for which an output that plays may ask for no sound, and the most that one frame adds to them. A frame that took long, such as after the computer slept, counts as a short one, so the device has the time to ask.
    static constexpr float kIdleSeconds = 3.0F;
    static constexpr float kIdleFrameSeconds = 0.1F;

    // Tells whether an output that plays went away, from the count of the blocks that its device asked for and whether the device stands still. An output that does not play, such as one that rests, never does, and has its whole time again once it plays.
    [[nodiscard]] bool isGone(bool plays, std::uint32_t blocks, bool stopped, float deltaSeconds) noexcept;

    // The output went away or refused to start, until `recover`, which tells whether it did.
    void lose() noexcept;
    [[nodiscard]] bool recover() noexcept;
    [[nodiscard]] bool isLost() const noexcept {
        return lost;
    }

    // Counts a frame without an output, and tells whether it is time to open the one that went away again.
    [[nodiscard]] bool isRetryDue(float deltaSeconds) noexcept;

  private:
    bool lost = false;
    std::uint32_t lastBlocks = 0;
    float idle = 0.0F;
    float waited = 0.0F;
};

} // namespace haylen::audio
