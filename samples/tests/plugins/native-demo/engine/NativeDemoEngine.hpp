#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>

#include "LoopbackTransport.hpp"
#include "MemoryMatchmaker.hpp"
#include "NativeDemoDesktop.hpp"
#include "NativeDemoServices.hpp"

namespace native_demo {

// The engine part of Native Demo. As it starts, it registers the object type "native-demo.Engine", so the test project sees through "haylen.types" that the app linked it in or the player loaded it and that the engine started it, adds the transport "native-demo.Loopback" and the matchmaker "native-demo.Lobbies" to the network, as a plugin of a store or of a cloud service adds its own, and starts its desktop half, which answers the methods and screens of the plugin where no native part in the language of the platform does. The part lives as long as the process, since its threads may still answer after an engine stopped.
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

    static const HaylenCoreTypeAccessorsTable kAccessors;

    HaylenObject transports{};
    HaylenObject matchmakers{};
    std::array<HaylenServiceRequirement, NativeDemoServices::kRequirementCount + 2> requirements{};
    LoopbackTransport loopback;
    MemoryMatchmaker lobbies;
    NativeDemoServices services;
    NativeDemoDesktop desktop{services};
};

} // namespace native_demo
