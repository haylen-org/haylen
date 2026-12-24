#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the sparks of C provide.
static const char TEST_SPARKS_SERVICE[] = "test.Sparks";

// The sparks of C. The calls `strike2D` and `strike3D` play an effect of the emitters `flash` and `smoke`, which the plugin writes itself, in the particles component of a node, spawn 5 particles of the flash and then 2 of each emitter, stop both, and answer how many particles live.
typedef struct TestSparksTable {
    HaylenResult (*strike2D)(void* self, uint64_t tree, uint64_t node, uint32_t* count, HaylenError* error);
    HaylenResult (*strike3D)(void* self, uint64_t tree, uint64_t node, uint32_t* count, HaylenError* error);
} TestSparksTable;

// The entry of the plugin `c-sparks`, a plugin of the engine written in C11 that plays particles in the nodes of the app in both dimensions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_sparks(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
