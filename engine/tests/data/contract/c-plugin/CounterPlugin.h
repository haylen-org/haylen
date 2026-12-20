#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the counter of C provides.
static const char TEST_COUNTER_SERVICE[] = "test.Counter";

// A gauge of the counter of C, an object of its type `c-counter.Gauge` with the property `level` and the method `reset`, which reads as unusable once it is retired.
typedef struct TestCounterGauge {
    double level;
    bool retired;
} TestCounterGauge;

// The counter of C: how many times its hook of `haylen.stage.update` ran and how many times it started, how many of its events `c-counter.Ticked` its own listener heard with the count of the last one, read through the type registry, how many times the engine released that listener, and its gauge.
typedef struct TestCounterTable {
    uint32_t (*getUpdates)(void* self);
    uint32_t (*getStarts)(void* self);
    uint32_t (*getHeard)(void* self);
    int64_t (*getLastCount)(void* self);
    uint32_t (*getReleases)(void* self);
    TestCounterGauge* (*getGauge)(void* self);
} TestCounterTable;

// The entry of the plugin `c-counter`, a plugin of the engine written in C11 that reaches the engine through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
