#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/MonitorClient.hpp"
#include "haylen/debug/MonitorsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Monitors`, which adds the monitors of plugins to the statistics of the debug plugin by name. A monitor leaves once it is removed, replaced or its owner ends.
class MonitorsService final : public MonitorsProvider {
  public:
    explicit MonitorsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MonitorClient monitor, HaylenOwner owner) override;
    void remove(HaylenHandle monitor) override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::debug
