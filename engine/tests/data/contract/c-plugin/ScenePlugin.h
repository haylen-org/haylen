#pragma once

#include <stddef.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the scene of C provides.
static const char TEST_SCENE_SERVICE[] = "test.Scene";

// The width and the height in pixels of the target that shows the scene, two meters wide and tall around its middle.
enum { TEST_SCENE_SIDE = 16 };

// The scene of C, a render world with a red square, a light and a camera: a model of a glTF file that joins it once it decoded, a move of the square and of the model to two places by the numbers that one data view holds, the light, which goes away and comes back, a view into a render target, a read of its pixels, whose count and bytes the plugin keeps, how many models of the asset type of the plugin the engine released, and the end of its owner.
typedef struct TestSceneTable {
    HaylenResult (*decodeModel)(void* self, const char* file, size_t size, HaylenError* error);
    bool (*hasModel)(void* self);
    HaylenResult (*move)(void* self, HaylenVec3 square, HaylenVec3 model, HaylenError* error);
    HaylenResult (*setLit)(void* self, bool lit, HaylenError* error);
    HaylenResult (*render)(void* self, HaylenError* error);
    HaylenResult (*read)(void* self, HaylenError* error);
    uint32_t (*getReads)(void* self);
    uint32_t (*getPixel)(void* self, uint32_t x, uint32_t y);
    uint32_t (*getReleases)(void* self);
    void (*retire)(void* self);
} TestSceneTable;

// The entry of the plugin `c-scene`, a plugin of the engine written in C11 that draws a scene of 3D through the contract alone and loads the files `.wall`, whose one digit is a number of squares, as `model3d`.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_scene(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
