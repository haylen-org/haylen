#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the tumbles of C.
static const char TEST_TUMBLE_SERVICE[] = "test.Tumble";

// The tumbles of C: `drop` lets a figure fall from a place in the 2D physics world of a tree, `hurl` finds the figure that a body is a part of, whoever made it, and throws the whole figure at a velocity, and `leave` ends its owner, which takes the figure of `drop` with it.
typedef struct TestTumbleTable {
    HaylenResult (*drop)(void* self, uint64_t tree, HaylenVec2 position, HaylenHandle* ragdoll, HaylenError* error);
    HaylenResult (*hurl)(void* self, uint64_t tree, HaylenHandle body, HaylenVec2 velocity, HaylenHandle* ragdoll, HaylenError* error);
    void (*leave)(void* self);
} TestTumbleTable;

// The entry of the plugin `c-tumble`, a plugin of the engine written in C11 that adds ragdolls to the 2D physics and throws those of the app through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tumble(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
