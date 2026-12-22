#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

// The entry of the process part of the plugin, which the generated project of the app lists next to the entry of the engine part and the players find in the same library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace native_demo {

// The process part of Native Demo, a plugin of the process scope from the library of the engine part, which starts once with the process before its first app and outlives every engine. It provides the service "native-demo.Engines", which counts the engines that start in the process, so the engine part of each app tells which engine of the process it is and an app that restarts sees the count of the process grow.
class NativeDemoProcess final {
  public:
    // The table of the service "native-demo.Engines", which only the parts of this plugin read. The function runs on the frame thread.
    struct EnginesTable {
        std::uint32_t (*countStart)(void* self);
    };

    static constexpr std::string_view kEngines = "native-demo.Engines";

    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static NativeDemoProcess& getInstance();
    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static std::uint32_t countStart(void* self);

    static const EnginesTable kEnginesTable;

    std::array<HaylenServiceProvision, 1> provisions{};
    std::uint32_t starts = 0;
};

} // namespace native_demo
