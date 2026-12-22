#pragma once

#include <cstdint>

#include "haylen/graphics/PresenterClient.hpp"
#include "haylen/graphics/PresenterProvider.hpp"

namespace haylen::graphics {

class FrameComposer;

// The presenter of the engine, which every composer holds and every engine provides as `haylen.graphics.Presenter`: it needs no image of the frames, keeps nothing of the markers, waits for the swapchains of the GPU device before the platform reads the input of the next frame and submits and presents each frame through the composer. It runs on the frame thread.
class PresenterService final : public PresenterProvider {
  public:
    explicit PresenterService(FrameComposer& owner) noexcept : composer(owner) {}

    [[nodiscard]] PresenterClient::Needs getNeeds() noexcept override;
    void mark(PresenterClient::FrameMarker marker, std::uint64_t frame) noexcept override;
    void beforeInputSample(std::uint64_t frame) override;
    void present(const PresenterClient::Frame& frame) override;
    void presentImage(std::uint64_t image, std::int32_t surface) override;

  private:
    FrameComposer& composer;
};

} // namespace haylen::graphics
