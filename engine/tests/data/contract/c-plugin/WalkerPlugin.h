#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the walkers of C.
static const char TEST_WALKER_SERVICE[] = "test.Walker";

// The walker of C: `spawn` makes a character in the physics world of a 2D tree at a place and walks it at a speed along x from a step hook, falling by the gravity of the world, `getPlace` tells where it stands and whether it stands on ground, and `leave` ends its owner, which takes the character and the hook with it.
typedef struct TestWalkerTable {
    HaylenResult (*spawn)(void* self, uint64_t tree, HaylenVec2 position, float speed, HaylenError* error);
    HaylenResult (*getPlace)(void* self, HaylenVec2* position, bool* grounded, HaylenError* error);
    void (*leave)(void* self);
} TestWalkerTable;

// The entry of the plugin `c-walker`, a plugin of the engine written in C11 that walks a character through the 2D physics of the app through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_walker(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
