#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The entry of the plugin, which the player finds in the side module by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_loaded_part(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace loaded_part_plugin {

// Counts the updates of its engine and answers `loaded-part.double` with twice the number that it receives and the count.
class LoadedPart final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "loaded-part";
    static constexpr std::string_view kMethod = "loaded-part.double";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult update(void* self, const HaylenStageContext* context, HaylenError* error);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject replies{};
    std::array<HaylenServiceRequirement, 3> requirements{};
    HaylenStageHook hook{};
    HaylenOwner owner = 0;
    std::uint64_t frames = 0;
};

} // namespace loaded_part_plugin
