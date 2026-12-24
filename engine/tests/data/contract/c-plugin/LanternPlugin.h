#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the lanterns of C provide.
static const char TEST_LANTERNS_SERVICE[] = "test.Lanterns";

// The lanterns of C: one that hangs under a node of a 2D tree as a child with a light, whose key the call returns, the light that a tree leaves at a point behind its occluders, and a lit canvas of the plugin with one light and one wall, or without the light of the canvas, which the engine refuses.
typedef struct TestLanternsTable {
    HaylenResult (*hang)(void* self, uint64_t tree, uint64_t node, float radius, uint64_t* lantern, HaylenError* error);
    HaylenResult (*measure)(void* self, uint64_t tree, float x, float y, HaylenColor* light, HaylenError* error);
    HaylenResult (*draw)(void* self, bool lit, HaylenError* error);
} TestLanternsTable;

// The entry of the plugin `c-lanterns`, a plugin of the engine written in C11 that lights the nodes of the app and a canvas of its own through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_lanterns(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
