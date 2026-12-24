#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/ActionSourceClient.hpp"
#include "haylen/input/ActionSourcesClient.hpp"
#include "haylen/input/ActionSourcesProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class ActionSources;
}

namespace haylen::input {

// The provider of `haylen.input.ActionSources`, which adds the sources of actions of plugins to the sources of the input of the player and reads each one before the action maps update, until they are removed or their owners end.
class ActionSourcesService final : public input::ActionSourcesProvider {
  public:
    explicit ActionSourcesService(input::ActionSources& target) noexcept : sources(target) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the sources, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(const input::ActionSourcesClient::Description& description, input::ActionSourceClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;

    // Reads every source of a plugin into the sources of the input, which the action maps read in the same stage.
    void read();

  private:
    struct Added {
        std::uint64_t id = 0;
        input::ActionSourceClient source;
    };

    input::ActionSources& sources;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Added> added;

    // The sources that a read walks, since a source may add and remove sources while it reads.
    std::vector<Added> reading;
    HaylenHandle next = 1;
};

} // namespace haylen::input
