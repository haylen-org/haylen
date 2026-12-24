#pragma once

#include <stddef.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the plates of C provide.
static const char TEST_PLATES_SERVICE[] = "test.Plates";

// The plate of C: a shape of lines and curves with a round hole and a dashed line around both, which `make` records into one draw list under an owner, `draw` draws into a canvas of the screen, `cut` gives a hole of another radius, `measure` tells the bounds of, `count` tells the outlines and points of its lines of, and `take` hands out the path itself of.
typedef struct TestPlatesTable {
    HaylenResult (*make)(void* self, HaylenOwner owner, float hole, HaylenError* error);
    HaylenResult (*draw)(void* self, HaylenError* error);
    HaylenResult (*cut)(void* self, float hole, HaylenError* error);
    HaylenResult (*measure)(void* self, HaylenRect* bounds, HaylenError* error);
    HaylenResult (*count)(void* self, float tolerance, size_t* outlines, size_t* points, HaylenError* error);
    HaylenHandle (*take)(void* self);
} TestPlatesTable;

// The entry of the plugin `c-plates`, a plugin of the engine written in C11 that keeps a path and draws it many times through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_plates(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
