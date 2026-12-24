#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the hills of C provide, and the name of their source of terrain tiles.
static const char TEST_HILLS_SERVICE[] = "test.Hills";
static const char TEST_HILLS_SOURCE[] = "c-hills.hills";

// The hills of C: whether their source of terrain tiles is there, which it is from the start.
typedef struct TestHillsTable {
    HaylenResult (*setPresent)(void* self, bool present, HaylenError* error);
} TestHillsTable;

// The entry of the plugin `c-hills`, a plugin of the engine written in C11 that brings the ground of a large world through the contract alone: every tile is level, 10 meters higher with each column and 1 meter higher with each row, and the hills end after column 3.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hills(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
