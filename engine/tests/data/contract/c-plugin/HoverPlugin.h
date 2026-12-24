#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the hovering bodies of C.
static const char TEST_HOVER_SERVICE[] = "test.Hover";

// The height above the ground, in world units, at which a body hovers, and the speed at which it jumps off what it lands on.
enum { TEST_HOVER_HEIGHT = 60, TEST_HOVER_JUMP = 300 };

// The hovering bodies of C: `lift` holds the body of a node of a 2D tree in the air by the force of a step hook, which casts its rays in one batch, `drop` takes the hook out, and the body then jumps off each body it lands on, which the events of the step tell. The plugin counts the landings and keeps the handle of the body that its rays found last.
typedef struct TestHoverTable {
    HaylenResult (*lift)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*drop)(void* self, HaylenError* error);
    uint32_t (*getLandings)(void* self);
    HaylenHandle (*getGround)(void* self);
} TestHoverTable;

// The entry of the plugin `c-hover`, a plugin of the engine written in C11 that casts rays, pushes the body of a node and hears its contacts through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hover(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
