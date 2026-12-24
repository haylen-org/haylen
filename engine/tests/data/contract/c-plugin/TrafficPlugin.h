#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the traffic of C provides.
static const char TEST_TRAFFIC_SERVICE[] = "test.Traffic";

// The traffic of C, one car on a lane that starts two meters above the origin of its render world: the place of the car on the lane, which the plugin keeps and gives its instance in every frame, and the end of its source of picks.
typedef struct TestTrafficTable {
    HaylenVec3 (*getPlace)(void* self);
    HaylenResult (*removeSource)(void* self, HaylenError* error);
} TestTrafficTable;

// The entry of the plugin `c-traffic`, a plugin of the engine written in C11 that drives the instances of a render world itself, draws them on the screen from the front of the car and tells the inspector where they stand on the lane.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_traffic(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
