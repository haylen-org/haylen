#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

#include "NativeDemoMemory.hpp"

// The entry of the process part of the plugin, which the generated project of the app lists next to the entry of the engine part and the players find in the same library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace native_demo_plugin {

// The process part of Native Demo, a plugin of the process scope from the library of the engine part, which starts once with the process before its first app and outlives every engine. It provides the service "native-demo.Engines", which counts the engines that start in the process, so the engine part of each app tells which engine of the process it is and an app that restarts sees the count of the process grow, and which hands that part what the plugin keeps from one app to the next.
class NativeDemoProcess final {
  public:
    // The table of the service "native-demo.Engines", which only the parts of this plugin read. The functions run on the frame thread.
    struct EnginesTable {
        std::uint32_t (*countStart)(void* self);
        NativeDemoMemory* (*getMemory)(void* self);
    };

    static constexpr std::string_view kEngines = "native-demo.Engines";

    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static void stopProcess(void* self);
    static void release(void* self);
    static std::uint32_t countStart(void* self);
    static NativeDemoMemory* getMemory(void* self);

    static const EnginesTable kEnginesTable;

    std::array<HaylenServiceProvision, 1> provisions{};
    std::array<HaylenServiceRequirement, 1> requirements{};
    HaylenObject replies{};
    std::uint32_t starts = 0;
    NativeDemoMemory memory;
};

} // namespace native_demo_plugin
