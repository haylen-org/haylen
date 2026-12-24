#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the stunts of C.
static const char TEST_STUNT_SERVICE[] = "test.Stunt";

// The stunts of C: `drop` lets a figure of a trunk and a head fall from a place in the 3D physics world of a tree, `knock` finds the figure that a body is a part of, whoever made it, and lets it fall limp, and `leave` ends its owner, which takes the figure of `drop` with it.
typedef struct TestStuntTable {
    HaylenResult (*drop)(void* self, uint64_t tree, HaylenVec3 position, HaylenHandle* ragdoll, HaylenError* error);
    HaylenResult (*knock)(void* self, uint64_t tree, HaylenHandle body, HaylenHandle* ragdoll, HaylenError* error);
    void (*leave)(void* self);
} TestStuntTable;

// The entry of the plugin `c-stunt`, a plugin of the engine written in C11 that adds ragdolls to the 3D physics and drops those of the app through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_stunt(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
