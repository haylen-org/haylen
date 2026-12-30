#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the knobs of C.
static const char TEST_KNOBS_SERVICE[] = "test.Knobs";

// The knobs of C: `emit` tells an event of the knob that a GUI made last, with its value, at any time, and `countNodes` counts the knobs that live and `plot` records the chart that every knob shows again, a line as high as it is told and its name in the caption font of the theme.
typedef struct TestKnobsTable {
    HaylenResult (*emit)(void* self, const char* event, const char* field, HaylenError* error);
    uint32_t (*countNodes)(void* self);
    HaylenResult (*plot)(void* self, float height, HaylenError* error);
} TestKnobsTable;

// The entry of the plugin `c-knobs`, a plugin of the engine written in C11 that adds the kind of nodes `knob`, a control that a pointer turns and the arrow keys step, which paints the draw list of a chart under a caption and tells the app its value with the events `change` and `settle` through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_knobs(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
