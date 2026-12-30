#pragma once

#include <stdbool.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the quill of C provides.
static const char TEST_QUILL_SERVICE[] = "test.Quill";

// What one part of the plugin last heard of a pen: whether a pen was there, whether it hovered, which only the layer hears, and what it reported.
typedef struct TestQuillReading {
    bool fromPen;
    bool hovering;
    float pressure;
    HaylenVec2 tilt;
    float rotation;
} TestQuillReading;

// The quill of C: the last reading of its filter of the input and the last one of its layer of the UI, which covers the window and takes no pointer.
typedef struct TestQuillTable {
    TestQuillReading (*getFiltered)(void* self);
    TestQuillReading (*getLayered)(void* self);
} TestQuillTable;

// The entry of the plugin `c-quill`, a plugin of the engine written in C11 that follows a pen through the contract alone, as a tool for drawing does.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_quill(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
