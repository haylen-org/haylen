#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the racer of C.
static const char TEST_RACER_SERVICE[] = "test.Racer";

// The racer of C: `enter` puts a car of its own at a place of the 3D physics world of a tree, `race` gives every car of that world the same throttle, whoever made it, and tells how many it drives, and `leave` ends its owner, which takes the car with it.
typedef struct TestRacerTable {
    HaylenResult (*enter)(void* self, uint64_t tree, HaylenVec3 position, HaylenError* error);
    HaylenResult (*race)(void* self, uint64_t tree, float throttle, uint32_t* driven, HaylenError* error);
    void (*leave)(void* self);
} TestRacerTable;

// The entry of the plugin `c-racer`, a plugin of the engine written in C11 that adds and drives the vehicles of the 3D physics through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_racer(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
