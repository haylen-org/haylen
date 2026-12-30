#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the gate of C provides.
static const char TEST_GATE_SERVICE[] = "test.Gate";

// The dimension of the physics world that a gate guards.
typedef enum TestGateDimension {
    TEST_GATE_DIMENSION_2D = 0,
    TEST_GATE_DIMENSION_3D = 1,
} TestGateDimension;

// The gate of C, a filter of the contacts of a world. The call `guard` adds it to the world of a tree, where it lets one body pass through every other and gives every other contact a bounce, and `open` removes the last one that `guard` added.
typedef struct TestGateTable {
    HaylenResult (*guard)(void* self, TestGateDimension dimension, uint64_t tree, HaylenHandle ghost, float restitution, HaylenError* error);
    HaylenResult (*open)(void* self, HaylenError* error);
} TestGateTable;

// The entry of the plugin `c-gate`, a plugin of the engine written in C11 that takes part in the contacts of both dimensions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_gate(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
