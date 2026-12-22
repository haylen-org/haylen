#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the runtime of the tiny language provides.
static const char TEST_TINY_SERVICE[] = "test.Tiny";

// The runtime of the tiny language: how many apps of the kind `tiny` it started in the process, how many of them from the code of its compiler, how many it stopped, how many lines their entries ran, how many times a saved entry ran again in development and how many times the debugger halted an app at a breakpoint.
typedef struct TestTinyTable {
    uint32_t (*getStarts)(void* self);
    uint32_t (*getCompiledStarts)(void* self);
    uint32_t (*getStops)(void* self);
    uint32_t (*getLines)(void* self);
    uint32_t (*getReloads)(void* self);
    uint32_t (*getHalts)(void* self);
} TestTinyTable;

// The entry of the plugin `c-tiny`, a plugin of the process written in C11 that runs the apps of the kind `tiny` through `haylen.core.Applications`. The entry `source/tiny/main.tiny` of such an app holds one statement on each line: `log <text>` writes the text to the log, and `fail <text>` fails the start of the app with the text. Its compiler writes the code `source/tiny/main.tinyc`, the line `tinyc 1` followed by the source, which the runtime starts in place of the source when the package holds it. In development a saved entry runs again in place, and the debugger halts the entry at the lines that the client names with `setBreakpoints` until the client sends `continue`.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiny(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
