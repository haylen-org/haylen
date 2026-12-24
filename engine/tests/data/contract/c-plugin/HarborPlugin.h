#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the harbor of C provides.
static const char TEST_HARBOR_SERVICE[] = "test.Harbor";

// The harbor of C: a flag of 1.2 by 0.8 meters that hangs along `x` from a pole at the origin and draws in a render world of the plugin, the wind that blows on it for some updates, where its lower corner away from the pole is, the water that it pours into one half of a box of one meter with a ball that stands in it, the height of the highest drop after some updates and the distance from the center of the ball to the nearest one, and the end of the owner of everything.
typedef struct TestHarborTable {
    HaylenResult (*blow)(void* self, HaylenVec3 wind, uint32_t updates, HaylenError* error);
    HaylenResult (*findCorner)(void* self, HaylenVec3* corner, HaylenError* error);
    HaylenResult (*pour)(void* self, HaylenVec3 ball, float radius, HaylenError* error);
    HaylenResult (*settle)(void* self, uint32_t updates, float* highest, float* nearest, HaylenError* error);
    void (*retire)(void* self);
} TestHarborTable;

// The entry of the plugin `c-harbor`, a plugin of the engine written in C11 that hangs a cloth and pours a liquid through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_harbor(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
