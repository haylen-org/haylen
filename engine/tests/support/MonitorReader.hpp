#pragma once

#include <memory>
#include <vector>

#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Monitor.hpp"

namespace haylen::test {

// Reads the monitors of the plugin and the history of a monitor into fresh vectors, the way a test compares them.
class MonitorReader final {
  public:
    [[nodiscard]] static std::vector<std::shared_ptr<debug::Monitor>> list(const debug::DebugPlugin& plugin) {
        std::vector<std::shared_ptr<debug::Monitor>> registered;
        plugin.readMonitors(registered);
        return registered;
    }

    [[nodiscard]] static std::vector<float> history(const debug::Monitor& monitor) {
        std::vector<float> values;
        monitor.readHistory(values);
        return values;
    }
};

} // namespace haylen::test
