#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the runtime of the tiny language provides.
static const char TEST_TINY_SERVICE[] = "test.Tiny";

// The runtime of the tiny language: how many apps of the kind `tiny` it started and stopped in the process, and how many lines their entries ran.
typedef struct TestTinyTable {
    uint32_t (*getStarts)(void* self);
    uint32_t (*getStops)(void* self);
    uint32_t (*getLines)(void* self);
} TestTinyTable;

// The entry of the plugin `c-tiny`, a plugin of the process written in C11 that runs the apps of the kind `tiny` through `haylen.core.Applications`. The entry `source/tiny/main.tiny` of such an app holds one statement on each line: `log <text>` writes the text to the log, and `fail <text>` fails the start of the app with the text.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiny(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
