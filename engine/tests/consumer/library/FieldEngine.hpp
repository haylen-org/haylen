#pragma once

#include <array>

#include "haylen/contract/HaylenContract.h"

#include "FieldBackend.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_consumer_field(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace consumer_field_plugin {

// The plugin of the library, which adds its backend of 2D navigation to the engine through the plugin contract alone.
class FieldEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);

    HaylenObject lifetimes{};
    HaylenObject backends{};
    std::array<HaylenServiceRequirement, 2> requirements{};
    HaylenOwner owner = 0;
    FieldBackend backend;
};

} // namespace consumer_field_plugin
