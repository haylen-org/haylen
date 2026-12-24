#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the bakes of C provide.
static const char TEST_BAKE_SERVICE[] = "test.Bake";

// The light that the bakes of C give a point: the illuminance of a surface there, the share of the grids and whether every grid around the point answered.
typedef struct TestBakeLight {
    HaylenVec3 illuminance;
    float share;
    bool complete;
} TestBakeLight;

// The bakes of C: the probes of red light that comes along the x axis of their grid, which the component of a node takes, a lamp of 100 candela in the render world of a tree, which shines by a profile to the front half of its directions alone, and the light that the grids of that world give a surface.
typedef struct TestBakeTable {
    HaylenResult (*lightGrid)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*addLamp)(void* self, uint64_t tree, HaylenError* error);
    HaylenResult (*sample)(void* self, uint64_t tree, HaylenVec3 point, HaylenVec3 normal, TestBakeLight* light, HaylenError* error);
} TestBakeTable;

// The entry of the plugin `c-bake`, a plugin of the engine written in C11 that brings baked light into scenes of 3D through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_bake(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
