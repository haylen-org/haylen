#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the motions of C provide.
static const char TEST_MOTIONS_SERVICE[] = "test.Motions";

// The motions of C: a call that gives the animator of a 3D node a skeleton of the bones `Hips` and `Hand` and the clips `stand` and `walk` that the plugin makes, plays `stand`, takes the motion of the hips to the node and hears the steps of the walk, a call that crossfades into `walk` over some seconds, and how many steps the plugin heard. The walk carries the hips two meters along the z axis in one second, with a step at its middle, and raises the hand by a quarter turn around the x axis. The plugin keeps no handle, so the animator alone holds what it plays.
typedef struct TestMotionsTable {
    HaylenResult (*animate)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*walk)(void* self, uint64_t tree, uint64_t node, float seconds, HaylenError* error);
    uint32_t (*countSteps)(void* self);
} TestMotionsTable;

// The entry of the plugin `c-motions`, a plugin of the engine written in C11 that makes skeletons and clips of 3D through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_motions(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
