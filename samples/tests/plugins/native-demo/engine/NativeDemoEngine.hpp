#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "LoopbackTransport.hpp"
#include "MemoryMatchmaker.hpp"
#include "NativeDemoDesktop.hpp"
#include "NativeDemoServices.hpp"

namespace native_demo {

// The engine part of Native Demo. As it starts, it registers the object type "native-demo.Engine", so the test project sees through "haylen.types" that the app linked it in or the player loaded it and that the engine started it, adds the transport "native-demo.Loopback" and the matchmaker "native-demo.Lobbies" to the network, as a plugin of a store or of a cloud service adds its own, answers the method "native-demo.engineInfo" itself on every platform, so the app reaches the part through the bridge whichever native parts the platform runs, and starts its desktop half, which answers the methods and screens of the plugin where no native part in the language of the platform does. The part lives as long as the process, since its threads may still answer after an engine stopped.
class NativeDemoEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static NativeDemoEngine& getInstance();
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static bool isValid(void* self, HaylenInstance target);

    HaylenResult addType(HaylenError* error) const;
    HaylenResult addNetwork(HaylenError* error);
    HaylenResult addHandler(HaylenError* error);

    static HaylenResult handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancelCall(void* self, std::uint64_t id);

    static constexpr std::array<std::string_view, 1> kMethods{"native-demo.engineInfo"};
    static const HaylenCoreTypeAccessorsTable kAccessors;
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    HaylenObject transports{};
    HaylenObject matchmakers{};
    std::array<HaylenServiceRequirement, NativeDemoServices::kRequirementCount + 2> requirements{};
    LoopbackTransport loopback;
    MemoryMatchmaker lobbies;
    NativeDemoServices services;
    NativeDemoDesktop desktop{services};
};

} // namespace native_demo
