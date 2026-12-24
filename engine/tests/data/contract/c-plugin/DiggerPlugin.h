#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the digger of C provides.
static const char TEST_DIGGER_SERVICE[] = "test.Digger";

// The digger of C: a trench of a depth in the terrain of the component of a node, three samples wide with one hole in its middle, the ground that it took, which it puts back, the height of the ground at a place, the hit of a ray that falls there from a height of 100 meters, and a cube of three cells on a side that it mines out of the tile map of the component of a node, around a cell, and puts back.
typedef struct TestDiggerTable {
    HaylenResult (*dig)(void* self, uint64_t tree, uint64_t node, uint32_t column, uint32_t row, float depth, HaylenError* error);
    HaylenResult (*fill)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*getHeight)(void* self, uint64_t tree, uint64_t node, float x, float z, float* height, HaylenError* error);
    HaylenResult (*drop)(void* self, uint64_t tree, uint64_t node, float x, float z, bool* hit, float* distance, HaylenError* error);
    HaylenResult (*mine)(void* self, uint64_t tree, uint64_t node, int32_t x, int32_t y, int32_t z, HaylenError* error);
    HaylenResult (*putBack)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
} TestDiggerTable;

// The entry of the plugin `c-digger`, a plugin of the engine written in C11 that digs in the terrains and the tile maps of an app through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_digger(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
