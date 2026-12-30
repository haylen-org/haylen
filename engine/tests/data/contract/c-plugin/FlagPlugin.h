#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the flags of C.
static const char TEST_FLAGS_SERVICE[] = "test.Flags";

// What the flags of C did: how often the plugin ran their components, how often it recorded the list of a flag and how often it gave a component its drawing.
typedef struct TestFlagsRecord {
    uint32_t runs;
    uint32_t recordings;
    uint32_t drawings;
} TestFlagsRecord;

// The flags of C: `tell` hands out the record, `lower` takes the drawing of the flag made last away, and `lowerNone` tries it on an object that is no component.
typedef struct TestFlagsTable {
    const TestFlagsRecord* (*tell)(void* self);
    HaylenResult (*lower)(void* self, HaylenError* error);
    HaylenResult (*lowerNone)(void* self, HaylenError* error);
} TestFlagsTable;

// The entry of the plugin `c-flags`, a plugin of the engine written in C11 that adds the component type `flag` of 2D nodes, a pennant as long as its property `length` that stands among the sprites of the app in the order of the tree, through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_flags(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
