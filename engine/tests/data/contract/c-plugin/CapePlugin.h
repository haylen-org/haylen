#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the capes of C provide.
static const char TEST_CAPES_SERVICE[] = "test.Capes";

// The capes of C: a call that dresses the animator of a 2D node, with the layer `cape` that plays a clip on one bone, the modifier `cape` of the kind of the plugin that turns that bone toward a node, and a listener of the events of the animator, and how many steps of the left foot the plugin heard.
typedef struct TestCapesTable {
    HaylenResult (*dress)(void* self, uint64_t tree, uint64_t node, uint64_t wind, HaylenError* error);
    uint32_t (*countSteps)(void* self);
} TestCapesTable;

// The entry of the plugin `c-capes`, a plugin of the engine written in C11 that adds the kind of skeleton modifier `c-capes.swing` through the contract alone. The kind turns the `bone` of its description toward its target by `speed` radians per second, from where the clips held it at first, and keeps the turn that it reached between the updates.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_capes(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
