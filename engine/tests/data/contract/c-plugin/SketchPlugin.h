#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the sketch of C provides.
static const char TEST_SKETCH_SERVICE[] = "test.Sketch";

// What the sketch heard and read: how many gestures it heard, the first letters of the type of the last one with the zero that ends them, where it happened, the time of a long press that acts now, and whether the player used a touch screen last.
typedef struct TestSketchReading {
    uint32_t gestures;
    char type[16];
    HaylenVec2 position;
    float longPressDuration;
    bool touched;
} TestSketchReading;

// The sketch of C, a drawing tool that opens over an app: a call that opens it, which shortens the long press and hears every gesture, one that closes it, which gives both back, and one that reads what it heard.
typedef struct TestSketchTable {
    HaylenResult (*open)(void* self, HaylenError* error);
    void (*close)(void* self);
    void (*read)(void* self, TestSketchReading* reading);
} TestSketchTable;

// The entry of the plugin `c-sketch`, a plugin of the engine written in C11 that changes the settings of the input and hears its gestures through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_sketch(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
