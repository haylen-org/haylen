#pragma once

#include <array>

#include "haylen/contract/HaylenContract.h"

// The entry of the process part of the plugin, which the generated project of the app lists next to the entry of the engine part, the players find in the library by its C name and the tests of the plugin run.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace {{SYMBOL}}_plugin {

// The process part of the {{TITLE}} plugin, a plugin of the process scope that starts once with the process before its first app and outlives every engine, where an SDK that starts once per process starts. It writes to the log of the engine as it starts.
class {{NAME}}Process final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void release(void* self);

    HaylenObject log{};
    std::array<HaylenServiceRequirement, 1> requirements{};
};

} // namespace {{SYMBOL}}_plugin
