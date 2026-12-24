#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the jingles of C provide.
static const char TEST_JINGLES_SERVICE[] = "test.Jingles";

// The jingles of C: a call that plays a sound file of the app on the bus `sfx`, decoded or streamed, and answers its voice.
typedef struct TestJinglesTable {
    HaylenResult (*play)(void* self, const char* path, bool streamed, HaylenHandle* voice, HaylenError* error);
} TestJinglesTable;

// The entry of the plugin `c-jingles`, a plugin of the engine written in C11 that plays the sounds of the app through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_jingles(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
