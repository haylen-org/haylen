#pragma once

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/graphics/OutputTapClient.hpp"
#include "haylen/graphics/OutputTapsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {

class FrameComposer;

// The provider of `haylen.graphics.OutputTaps`, which hands the image of every output of every frame to the taps of plugins until they are removed or their owners end.
class OutputTapsService final : public OutputTapsProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose composer draws the outputs, once the plugin starts.
    void start(core::Engine& owner) noexcept;

    // Lets go of every tap once the plugin stops.
    void stop();

    [[nodiscard]] HaylenHandle add(OutputTapClient tap, HaylenOwner owner) override;
    void remove(HaylenHandle tap) override;

  private:
    core::Engine* engine = nullptr;
    FrameComposer* composer = nullptr;
    core::OwnedEntries<core::Connection> taps{[](core::Connection connection) { connection.disconnect(); }};
};

} // namespace haylen::graphics
