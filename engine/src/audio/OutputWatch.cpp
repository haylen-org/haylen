#include "audio/OutputWatch.hpp"

#include <algorithm>
#include <utility>

namespace haylen::audio {

bool OutputWatch::isGone(bool plays, std::uint32_t blocks, bool stopped, float deltaSeconds) noexcept {
    const bool asked = std::exchange(lastBlocks, blocks) != blocks;
    idle = plays && !asked ? idle + std::min(deltaSeconds, kIdleFrameSeconds) : 0.0F;
    return plays && (stopped || idle >= kIdleSeconds);
}

void OutputWatch::lose() noexcept {
    lost = true;
    waited = 0.0F;
}

bool OutputWatch::recover() noexcept {
    return std::exchange(lost, false);
}

bool OutputWatch::isRetryDue(float deltaSeconds) noexcept {
    if (!lost) {
        return false;
    }

    waited += deltaSeconds;
    if (waited < kRetrySeconds) {
        return false;
    }

    waited = 0.0F;
    return true;
}

} // namespace haylen::audio
