#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "ArRuntime.hpp"
#include "LoopbackTransport.hpp"
#include "MemoryMatchmaker.hpp"
#include "MemorySaves.hpp"
#include "NativeDemoDesktop.hpp"
#include "NativeDemoProcess.hpp"
#include "NativeDemoServices.hpp"

namespace native_demo_plugin {

// The engine part of Native Demo. As it starts, it registers the object type "native-demo.Engine", so the test project sees through "haylen.types" that the app linked it in or the player loaded it and that the engine started it, adds the transport "native-demo.Loopback" and the matchmaker "native-demo.Lobbies" to the network and the save backend "native-demo.Saves" to the storage, as a plugin of a store or of a cloud service adds its own, counts its start with the service "native-demo.Engines" of the process part of the plugin, answers the methods "native-demo.engineInfo", with the number of its engine in the process, "native-demo.windowHandles", with the window that the system gave the app, "native-demo.addArRuntime" and "native-demo.removeArRuntime" itself on every platform, so the app reaches the part through the bridge whichever native parts the platform runs, adds the runtime of XR "nativeDemo" of `ArRuntime` while the app asks for it, and starts its desktop half, which answers the methods and screens of the plugin where no native part in the language of the platform does. Each engine runs a part of its own, whose threads end as the engine stops it, while the process part keeps what the next app finds again.
class NativeDemoEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static bool isValid(void* self, HaylenInstance target);
    static HaylenResult followRuntime(void* self, const HaylenStageContext* context, HaylenError* error);

    HaylenResult addType(HaylenError* error) const;
    HaylenResult addNetwork(HaylenError* error);
    HaylenResult addSaves(HaylenError* error);
    HaylenResult addHandler(HaylenError* error);

    static HaylenResult handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancelCall(void* self, std::uint64_t id);
    void answer(const HaylenPlatformNativeCallsCall& call);

    // The window system of the app and the names of the native handles of its window that the engine hands the part, as JSON, on the frame thread.
    [[nodiscard]] std::string describeWindow() const;

    void addArRuntime(std::uint64_t call);
    void removeArRuntime(std::uint64_t call);
    void failCall(std::uint64_t call, std::string_view message) const;

    static constexpr std::array<std::string_view, 4> kMethods{"native-demo.engineInfo", "native-demo.windowHandles", "native-demo.addArRuntime", "native-demo.removeArRuntime"};
    // The names of the window systems of `haylen.platform.NativeHandles` by their values.
    static constexpr std::array<std::string_view, 8> kWindowSystems{"none", "appKit", "uiKit", "android", "win32", "x11", "wayland", "web"};
    static constexpr std::array<HaylenString, 1> kBeforeXr{{{"haylen.xr", 9}}};
    static const HaylenCoreTypeAccessorsTable kAccessors;
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    HaylenObject transports{};
    HaylenObject matchmakers{};
    HaylenObject saveBackends{};
    HaylenObject window{};
    HaylenObject xrRuntimes{};
    HaylenObject engines{};
    std::array<HaylenServiceRequirement, NativeDemoServices::kRequirementCount + 6> requirements{};
    HaylenStageHook arHook{};
    ArRuntime ar{window};
    HaylenHandle arHandle = 0;
    std::uint32_t engine = 0;
    LoopbackTransport loopback;
    MemoryMatchmaker lobbies;
    MemorySaves saves;
    NativeDemoServices services;
    NativeDemoDesktop desktop{services};
};

} // namespace native_demo_plugin
