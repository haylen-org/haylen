#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the gaits of C provide.
static const char TEST_GAITS_SERVICE[] = "test.Gaits";

// The gaits of C: calls that play the one state graph of the plugin on the animator of a 2D node and on that of a 3D node, whose states `stand` and `walk` play the clips of those names, a call that sets the parameter `speed` of both characters, which walk above 0.5, a call that sends both back to the state `stand` along the transitions, a call that fires the trigger `halt` of both, and how many changes of state the plugin heard. A hook of the stage before the updates moves the players.
typedef struct TestGaitsTable {
    HaylenResult (*playOn2D)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*playOn3D)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*setSpeed)(void* self, double speed, HaylenError* error);
    HaylenResult (*rest)(void* self, HaylenError* error);
    HaylenResult (*halt)(void* self, HaylenError* error);
    uint32_t (*countChanges)(void* self);
} TestGaitsTable;

// The entry of the plugin `c-gaits`, a plugin of the engine written in C11 that plays a state graph on the characters of both dimensions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_gaits(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
