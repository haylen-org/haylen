#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the muffle of C provides.
static const char TEST_MUFFLE_SERVICE[] = "test.Muffle";

// The muffle of C: a call that moves the lowpass of the bus `music` to a cutoff over some seconds, also while the game is paused, a call that sets the threshold of the limiter that the engine put on the bus `master`, and one that takes the lowpass off the bus.
typedef struct TestMuffleTable {
    HaylenResult (*moveTo)(void* self, float cutoff, float seconds, HaylenError* error);
    HaylenResult (*setCeiling)(void* self, float threshold, HaylenError* error);
    HaylenResult (*takeOff)(void* self, HaylenError* error);
} TestMuffleTable;

// The entry of the plugin `c-muffle`, a plugin of the engine written in C11 that muffles the music of an app behind a menu, with an effect of the engine that it makes, animates and removes through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_muffle(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
