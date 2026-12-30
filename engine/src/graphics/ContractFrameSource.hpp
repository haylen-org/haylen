#pragma once

#include <cstddef>

#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"

namespace haylen::graphics {

// A frame source of a plugin that `haylen.graphics.FrameSources` added, which hands every call of the composer to the client of its object, the passes of an entry from a step of the render graph and its draws from a pass over its destination. A call that fails throws the error of the contract, which ends the frame as a draw that fails does.
class ContractFrameSource final : public FrameSource {
  public:
    explicit ContractFrameSource(FrameSourceClient value) noexcept : client(value) {}

    void beginFrame(FrameComposer& composer) override;
    void closeEntry() override;
    void prepare(FrameComposer& composer) override;
    void upload(FrameComposer& composer) override;
    [[nodiscard]] bool readsScreen() const override;
    [[nodiscard]] bool usesWindowDepth() const override;
    void addOffscreenPasses(FrameComposer& composer, std::size_t entry) override;
    void addCompositePasses(FrameComposer& composer, std::size_t entry, FrameTarget& target) override;
    void endFrame() noexcept override;
    void reportStats(debug::Counters& counters) const override;

  private:
    FrameSourceClient client;
};

} // namespace haylen::graphics
