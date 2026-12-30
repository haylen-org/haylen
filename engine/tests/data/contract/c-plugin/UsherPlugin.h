#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the usher of C.
static const char TEST_USHER_SERVICE[] = "test.Usher";

// The usher of C: `getLog` returns what it heard, one entry in each line, such as `click save` or `+checkout artist/7`, and `hideLast` hides the GUI whose event it heard last.
typedef struct TestUsherTable {
    const char* (*getLog)(void* self);
    HaylenResult (*hideLast)(void* self, HaylenError* error);
} TestUsherTable;

// The entry of the plugin `c-usher`, a plugin of the engine written in C11 that follows the screens that the app shows and the clicks on every GUI, as an analytics does, without a call of the app.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_usher(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
