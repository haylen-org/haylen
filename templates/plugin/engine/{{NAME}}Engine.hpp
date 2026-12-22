#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <nlohmann/json.hpp>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The entry of the plugin, which the generated project of the app lists, the players find in the library by its C name and the tests of the plugin run.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace {{SYMBOL}} {

// The engine part of the {{TITLE}} plugin, which joins every engine of the app through the plugin contract alone, so it ships as source or as the prebuilt binaries of "haylen plugin package". It answers `{{ID}}.echo` wherever no native part of the plugin in the language of the platform answers it, such as in the desktop player and in the Windows and Linux apps, hooks the update stage of the frame and writes to the log of the engine once the first frame of each engine updated.
class {{NAME}}Engine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "{{ID}}";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static HaylenResult update(void* self, const HaylenStageContext* context, HaylenError* error);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    // Tells whether a native part of the plugin in the language of the platform answers its calls, such as its Swift part in the macOS app.
    [[nodiscard]] bool hasPlatformPart() const;
    HaylenResult addHandler(HaylenError* error);

    // Answers `{{ID}}.echo` with the message it receives, and sends it to the app again as the `{{ID}}.echoed` event.
    void echo(std::uint64_t call, const nlohmann::json& params) const;
    void resolve(std::uint64_t call, bool ok, std::string_view json) const;
    HaylenResult write(std::string_view message, HaylenError* error) const;

    static {{NAME}}Engine instance;

    HaylenObject log{};
    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject replies{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 5> requirements{};
    HaylenStageHook hook{};
    HaylenOwner owner = 0;
    std::uint64_t frames = 0;
};

} // namespace {{SYMBOL}}
