#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the tiles of C provide.
static const char TEST_TILES_SERVICE[] = "test.Tiles";

// The tiles of C: how many of their assets the engine released, a type that takes the place of `texture`, and the end of the owner of both types.
typedef struct TestTilesTable {
    uint32_t (*getReleases)(void* self);
    HaylenResult (*replaceTextures)(void* self, HaylenError* error);
    void (*retire)(void* self);
} TestTilesTable;

// The entry of the plugin `c-tiles`, a plugin of the engine written in C11 that adds the asset type `c-tiles.tile` through the contract alone, whose files `.tile` hold the digits of a width and a height, such as `3 2`, and whose loads hand out a texture of the engine of that size.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiles(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
