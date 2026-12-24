#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the pictures of C provide.
static const char TEST_PICTURES_SERVICE[] = "test.Pictures";

// The width and the height of the picture in pixels.
enum { TEST_PICTURE_SIDE = 4 };

// The picture of C, a dynamic texture that the plugin paints: its handle, a region that takes one color, a read of its pixels, whose count and first bytes the plugin keeps, a canvas into a render target of the size of the picture, which shows the left half of the picture beside a mesh of one color, a read of that target into the same pixels, how many times the plugin painted it again after another GPU device replaced a lost one, and the end of its owner.
typedef struct TestPicturesTable {
    HaylenHandle (*getTexture)(void* self);
    HaylenResult (*paint)(void* self, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color, HaylenError* error);
    HaylenResult (*read)(void* self, HaylenError* error);
    HaylenResult (*drawTarget)(void* self, HaylenError* error);
    HaylenResult (*readTarget)(void* self, HaylenError* error);
    uint32_t (*getReads)(void* self);
    uint32_t (*getPixel)(void* self, uint32_t x, uint32_t y);
    uint32_t (*getRestores)(void* self);
    void (*retire)(void* self);
} TestPicturesTable;

// The entry of the plugin `c-pictures`, a plugin of the engine written in C11 that makes, changes and reads a texture and draws it into a render target through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_pictures(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
