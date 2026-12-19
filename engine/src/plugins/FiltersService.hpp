#pragma once

#include <map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/input/FilterClient.hpp"
#include "haylen/input/FiltersProvider.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {
class Viewport;
}

namespace haylen::input {
class Filters;
}

namespace haylen::plugins {

// The provider of `haylen.input.Filters`, which adds the filters of plugins to the filters of the input of the player, each one hearing the input with its positions in the units of the design of the app, or in the points of a display that a plugin provides. A filter leaves once it is removed or its owner ends.
class FiltersService final : public input::FiltersProvider {
  public:
    explicit FiltersService(input::Filters& target) noexcept : filters(target) {}

    // Takes the engine, whose viewport turns positions into the units of the design, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(input::FilterClient filter, HaylenOwner owner) override;
    void remove(HaylenHandle filter) override;

    [[nodiscard]] static input::FilterClient::Input describe(const platform::Event& event, const graphics::Viewport& viewport);

  private:
    input::Filters& filters;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
