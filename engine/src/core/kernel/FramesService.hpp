#pragma once

#include "haylen/core/Frames.hpp"
#include "haylen/core/FramesProvider.hpp"

namespace haylen::core {

class LifetimesService;

// The provider of `haylen.core.Frames`, which hands the requests and marks of plugins to the frames of the engine and reads its markers.
class FramesService final : public FramesProvider {
  public:
    FramesService(Frames& engineFrames, const LifetimesService& owners) noexcept : frames(engineFrames), lifetimes(owners) {}

    void requestFrame(HaylenOwner target) override;
    void requestFrameAfter(HaylenOwner target, double seconds) override;
    void markIncomplete() noexcept override;
    [[nodiscard]] FramesClient::Marker getMarker() noexcept override;

  private:
    Frames& frames;
    const LifetimesService& lifetimes;
};

} // namespace haylen::core
