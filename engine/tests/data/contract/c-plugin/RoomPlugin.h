#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the rooms of C provide.
static const char TEST_ROOM_SERVICE[] = "test.Room";

// The rooms of C: a floor of three by three slabs that the component of a node takes, and a slab that lands on the first tile under a place from above.
typedef struct TestRoomTable {
    HaylenResult (*build)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*stack)(void* self, float x, float z, HaylenError* error);
} TestRoomTable;

// The entry of the plugin `c-room`, a plugin of the engine written in C11 that makes a tileset of a mesh and a material of its own and lays a map out of it through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_room(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
