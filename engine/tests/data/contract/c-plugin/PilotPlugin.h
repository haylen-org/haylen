#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the pilot of C provides.
static const char TEST_PILOT_SERVICE[] = "test.Pilot";

// The pilot of C, which makes an action map of its own with the action "fire" on the key F as its engine starts, counts how often it heard the action go down and up, and reads whether it is down in the frame and in the fixed step. It also records the steps that its caller asks for, plays them into its map from the bytes of the recording and moves the playback on, telling whether it finished.
typedef struct TestPilotTable {
    uint32_t (*getPresses)(void* self);
    uint32_t (*getReleases)(void* self);
    HaylenResult (*isFiring)(void* self, bool* firing, HaylenError* error);
    HaylenResult (*isFiringInStep)(void* self, bool* firing, HaylenError* error);
    HaylenResult (*record)(void* self, HaylenError* error);
    HaylenResult (*replay)(void* self, HaylenError* error);
    HaylenResult (*advance)(void* self, bool* finished, HaylenError* error);
    HaylenResult (*land)(void* self, HaylenError* error);
} TestPilotTable;

// The entry of the plugin `c-pilot`, a plugin of the engine written in C11 that reaches the actions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_pilot(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
