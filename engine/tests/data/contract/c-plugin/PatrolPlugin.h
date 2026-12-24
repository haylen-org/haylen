#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the patrols of C provide.
static const char TEST_PATROLS_SERVICE[] = "test.Patrols";

// The patrols of C. The call `join2D` takes a mesh and a crowd of 2D that somebody hands over, asks the mesh for the way between two points and puts an agent of the plugin on it, and answers the length of the way. The call `send3D` asks the mesh of the world of a 3D node for the way from a place to a goal, sends the agent of the node there, listens for its arrival and puts an agent of the plugin beside it that walks to the same goal, and answers the length of the way. The call `raise3D` bakes a floor of 40 by 20 meters with the backend `recast`, gives it to the world of a 3D tree and answers it as the object that scripts and C++ take, and the call `clear3D` takes it out of the world and lets it go. The call `getArrival` answers how many arrivals the plugin heard and where the last one was.
typedef struct TestPatrolsTable {
    HaylenResult (*join2D)(void* self, HaylenInstance mesh, HaylenInstance crowd, HaylenVec2 start, HaylenVec2 goal, float* length, HaylenError* error);
    HaylenResult (*send3D)(void* self, uint64_t tree, uint64_t node, HaylenVec3 start, HaylenVec3 goal, float* length, HaylenError* error);
    HaylenResult (*raise3D)(void* self, uint64_t tree, HaylenInstance* mesh, HaylenError* error);
    HaylenResult (*clear3D)(void* self, uint64_t tree, HaylenError* error);
    uint32_t (*getArrival)(void* self, HaylenVec3* position);
} TestPatrolsTable;

// The entry of the plugin `c-patrols`, a plugin of the engine written in C11 that reaches the navigation of the app in both dimensions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_patrols(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
