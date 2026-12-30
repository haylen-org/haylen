#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the haze of C.
static const char TEST_HAZE_SERVICE[] = "test.Haze";

// The haze of C: `record` takes the shader of the haze and the two images of a puppet with the normal map of its body, 0 for none, and records both once, `drawHaze` lays the haze over an area of the canvas that is open, and `drawPuppet` draws the puppet with its feet at a place of that canvas, among what else the canvas sorts.
typedef struct TestHazeTable {
    HaylenResult (*record)(void* self, HaylenBytes shader, HaylenHandle body, HaylenHandle hat, HaylenHandle normalMap, HaylenError* error);
    HaylenResult (*drawHaze)(void* self, HaylenError* error);
    HaylenResult (*drawPuppet)(void* self, HaylenVec2 feet, HaylenError* error);
} TestHazeTable;

// The entry of the plugin `c-haze`, a plugin of the engine written in C11 whose effect of the screen shades a glass with a shader of its own and whose puppet of two images stands among the sprites of the app, through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_haze(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
