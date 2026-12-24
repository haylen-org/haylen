#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the converters of C provide.
static const char TEST_CONVERTERS_SERVICE[] = "test.Converters";

// The converters of C, whose owner `retire` ends, which removes both of them.
typedef struct TestConvertersTable {
    void (*retire)(void* self);
} TestConvertersTable;

// The entry of the plugin `c-converters`, a plugin of the engine written in C11 that adds two converters through the contract alone: the files `.dots`, whose lines of `#` and `.` are the rows of an image, load as `texture` from a BMP file, and the files `.shape`, whose text names the file with the three points of a triangle beside them, load as `model3d` from a GLB file.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_converters(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
