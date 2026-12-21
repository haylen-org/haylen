#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>

#include "LoopbackTransport.hpp"
#include "MemoryMatchmaker.hpp"

namespace native_demo {

// The plugin of the engine of Native Demo. As it starts, it registers the object type "native-demo.Engine", so the test project sees through "haylen.types" that the app linked it in or the player loaded it and that the engine started it, and it adds the transport "native-demo.Loopback" and the matchmaker "native-demo.Lobbies" to the network, as a plugin of a store or of a cloud service adds its own.
class NativeDemoEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static bool isValid(void* self, HaylenInstance target);

    HaylenResult addType(HaylenError* error) const;
    HaylenResult addNetwork(HaylenError* error);

    static NativeDemoEngine instance;
    static const HaylenCoreTypeAccessorsTable kAccessors;

    HaylenObject types{};
    HaylenObject transports{};
    HaylenObject matchmakers{};
    std::array<HaylenServiceRequirement, 3> requirements{};
    LoopbackTransport loopback;
    MemoryMatchmaker lobbies;
};

} // namespace native_demo
