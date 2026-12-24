#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the puppets of C provide.
static const char TEST_PUPPETS_SERVICE[] = "test.Puppets";

// The puppets of C: a call that gives the animator of a 2D node a skeleton that the plugin makes over the texture of a handle, whose clip `sway` turns the bone `root` by a quarter turn in one second and whose atlas plays its two frames in the animation `blink`, and a call that gives it the skeleton of a file of the package. The plugin keeps no handle, so the animator alone holds the skeleton afterwards.
typedef struct TestPuppetsTable {
    HaylenResult (*build)(void* self, uint64_t tree, uint64_t node, HaylenHandle texture, HaylenError* error);
    HaylenResult (*wear)(void* self, uint64_t tree, uint64_t node, HaylenString path, HaylenError* error);
} TestPuppetsTable;

// The entry of the plugin `c-puppets`, a plugin of the engine written in C11 that makes sprite atlases and skeletons through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_puppets(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
