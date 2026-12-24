#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the karts of C.
static const char TEST_KART_SERVICE[] = "test.Kart";

// The karts of C: `enter` puts a car seen from above at a place of the 2D physics world of a tree, `race` gives every car of that world the same throttle and steering, whoever made it, and tells how many it drives, and `leave` ends its owner, which takes the car with it.
typedef struct TestKartTable {
    HaylenResult (*enter)(void* self, uint64_t tree, HaylenVec2 position, HaylenError* error);
    HaylenResult (*race)(void* self, uint64_t tree, float throttle, float steering, uint32_t* driven, HaylenError* error);
    void (*leave)(void* self);
} TestKartTable;

// The entry of the plugin `c-kart`, a plugin of the engine written in C11 that adds and drives the vehicles of the 2D physics through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_kart(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
