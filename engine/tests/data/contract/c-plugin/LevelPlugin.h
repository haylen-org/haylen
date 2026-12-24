#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the levels of C provide.
static const char TEST_LEVELS_SERVICE[] = "test.Levels";

// The levels of C: a call that loads a Tiled map and shows it from then on, one that picks the layer that draws, or the whole map for an empty name, and one that moves the camera.
typedef struct TestLevelsTable {
    HaylenResult (*open)(void* self, const char* path, HaylenError* error);
    void (*show)(void* self, const char* layer);
    void (*look)(void* self, float x, float y);
} TestLevelsTable;

// The entry of the plugin `c-levels`, a plugin of the engine written in C11 that draws the maps of an app with their animated tiles in every frame through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_levels(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
