#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the shelters of C.
static const char TEST_SHELTER_SERVICE[] = "test.Shelter";

// The shelters of C: `blow` pushes the bodies of the 2D physics world of a tree up, besides those in the hold of a boat, and `flood` fills the 3D one with water that stays out of the hold of a hull. The function `open` takes the holds away. The functions `muffle` and `muffle3D` follow a voice through the walls of the 2D and the 3D world, and `getBlocked` tells how much of the one followed last they hide. The function `leave` ends the owner of all of it.
typedef struct TestShelterTable {
    HaylenResult (*blow)(void* self, uint64_t tree, HaylenHandle boat, HaylenError* error);
    HaylenResult (*flood)(void* self, uint64_t tree, HaylenHandle hull, HaylenError* error);
    HaylenResult (*open)(void* self, HaylenError* error);
    HaylenResult (*muffle)(void* self, uint64_t tree, HaylenHandle voice, HaylenError* error);
    HaylenResult (*muffle3D)(void* self, uint64_t tree, HaylenHandle voice, HaylenError* error);
    HaylenResult (*getBlocked)(void* self, float* share, HaylenError* error);
    uint32_t (*countBodies)(void* self);
    void (*leave)(void* self);
} TestShelterTable;

// The entry of the plugin `c-shelter`, a plugin of the engine written in C11 that adds force fields with the regions that they leave out and occlusions of sounds to the physics of both dimensions through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_shelter(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
