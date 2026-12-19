#pragma once

#include <array>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::core {

// The launch phases of the process by the names that the plugin contract gives them, such as `haylen.launch.early`, in the order they run.
class LaunchPhaseNames final : public EnumTable<Kernel::Phase, LaunchPhaseNames> {
  public:
    static constexpr std::array<Entry, 3> kNames{{{PluginDefinition::kEarly, Value::Early}, {PluginDefinition::kPlatform, Value::Platform}, {PluginDefinition::kReady, Value::Ready}}};
};

} // namespace haylen::core
