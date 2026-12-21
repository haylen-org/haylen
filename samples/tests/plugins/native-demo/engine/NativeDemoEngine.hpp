#pragma once

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>

namespace native_demo {

// The plugin of the engine of Native Demo, which registers the object type "native-demo.Engine" as it starts, so the test project sees through "haylen.types" that the app linked it in or the player loaded it and that the engine started it.
class NativeDemoEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenString text(const char* value);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static bool isValid(void* self, HaylenInstance target);

    static NativeDemoEngine instance;
    static const HaylenCoreTypeAccessorsTable kAccessors;

    HaylenObject types{};
    HaylenServiceRequirement requirement{};
};

} // namespace native_demo
