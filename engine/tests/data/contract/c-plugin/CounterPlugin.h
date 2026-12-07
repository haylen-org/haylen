#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the counter of C provides.
static const char TEST_COUNTER_SERVICE[] = "test.Counter";

// The counter of C: how many times its hook of `haylen.stage.update` ran and how many times it started.
typedef struct TestCounterTable {
    uint32_t (*getUpdates)(void* self);
    uint32_t (*getStarts)(void* self);
} TestCounterTable;

// The entry of the plugin `c-counter`, a plugin of the engine written in C11 that reaches the engine through the contract alone.
HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
