#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the outpost of C provides.
static const char TEST_OUTPOST_SERVICE[] = "test.Outpost";

// The samples along each side of the ground, the layers of its blocks, the cells of the house and the text that the outpost keeps of a failure.
enum { TEST_OUTPOST_SIDE = 17, TEST_OUTPOST_LAYERS = 20, TEST_OUTPOST_HOUSE_SIDE = 6, TEST_OUTPOST_HOUSE_FLOORS = 3, TEST_OUTPOST_SENTENCE = 512 };
enum { TEST_OUTPOST_GRASS = 1, TEST_OUTPOST_DIRT = 2, TEST_OUTPOST_STONE = 3 };

// What the outpost made: how many of its answers came, the outcome of each generator, the ground before and after the rain, its blocks, the tiles of the house, 0 for air and 1 for a room, and the sentence of the last answer without a result.
typedef struct TestOutpostWorld {
    uint32_t answers;
    uint32_t groundOutcome;
    uint32_t blocksOutcome;
    uint32_t houseOutcome;
    float hill[TEST_OUTPOST_SIDE * TEST_OUTPOST_SIDE];
    float ground[TEST_OUTPOST_SIDE * TEST_OUTPOST_SIDE];
    int32_t blocks[TEST_OUTPOST_SIDE * TEST_OUTPOST_LAYERS * TEST_OUTPOST_SIDE];
    int32_t house[TEST_OUTPOST_HOUSE_SIDE * TEST_OUTPOST_HOUSE_FLOORS * TEST_OUTPOST_HOUSE_SIDE];
    char sentence[TEST_OUTPOST_SENTENCE];
} TestOutpostWorld;

// The outpost of C, a place on a hill that a plugin generates: a call that wears the hill and then turns it into blocks, one that builds the house from rooms, one that asks for a house whose rooms never fit, one that names more samples than the hill has, and what it made.
typedef struct TestOutpostTable {
    HaylenResult (*makeGround)(void* self, HaylenError* error);
    HaylenResult (*buildHouse)(void* self, HaylenError* error);
    HaylenResult (*buildImpossibleHouse)(void* self, HaylenError* error);
    HaylenResult (*makeBrokenGround)(void* self, HaylenError* error);
    const TestOutpostWorld* (*getWorld)(void* self);
} TestOutpostTable;

// The entry of the plugin `c-outpost`, a plugin of the engine written in C11 that makes ground, blocks and tiles with the generators of the engine through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_outpost(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
