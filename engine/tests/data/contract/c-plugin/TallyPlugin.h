#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the tally of C provides.
static const char TEST_TALLY_SERVICE[] = "test.Tally";

// The tally of C: how many of its devices nobody released yet, and the passes and the frames that the engine gave all of them.
typedef struct TestTallyTable {
    uint32_t (*getAlive)(void* self);
    uint32_t (*getPasses)(void* self);
    uint32_t (*getCommits)(void* self);
} TestTallyTable;

// The process entry of the plugin `c-tally`, which wraps the GPU devices of every graphics API of the machine in devices written in C11 that count the passes and the frames and pass every call on to the device under them.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tally_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
