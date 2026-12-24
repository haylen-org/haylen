#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the bumpers of C.
static const char TEST_BUMPERS_SERVICE[] = "test.Bumpers";

// The speed in meters per second that a bumper gives what touches it.
enum { TEST_BUMPER_SPEED = 8 };

// The bumpers of C: `arm` makes the body of a node of a 3D tree a bumper of a pinball table, which throws each body that touches it away along the normal of the contact, as the events of the step tell, and counts them. The function `look` casts two rays up from the bumper in one batch and answers the key of the node of the body that the first one hits, or 0.
typedef struct TestBumpersTable {
    HaylenResult (*arm)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*look)(void* self, uint64_t* node, HaylenError* error);
    uint32_t (*getBumps)(void* self);
} TestBumpersTable;

// The entry of the plugin `c-bumpers`, a plugin of the engine written in C11 that hears the contacts of a 3D world, casts rays and pushes bodies through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_bumpers(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
