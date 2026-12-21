#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"

namespace {{SYMBOL}} {

// The engine part of the {{TITLE}} plugin, which joins every engine of the app through the plugin contract alone, so it ships as source or as the prebuilt binaries of "haylen plugin package". It hooks the update stage of the frame and writes to the log of the engine once the first frame of each engine updated.
class {{NAME}}Engine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "{{ID}}";

    static HaylenString text(std::string_view value);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static HaylenResult update(void* self, const HaylenStageContext* context, HaylenError* error);

    HaylenResult write(std::string_view message, HaylenError* error) const;

    static {{NAME}}Engine instance;

    HaylenObject log{};
    HaylenServiceRequirement requirement{};
    HaylenStageHook hook{};
    std::uint64_t frames = 0;
};

} // namespace {{SYMBOL}}
