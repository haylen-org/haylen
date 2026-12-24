#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the studio of C provides.
static const char TEST_STUDIO_SERVICE[] = "test.Studio";

// The studio of C, whose function ends the owner of everything that the plugin added.
typedef struct TestStudioTable {
    void (*retire)(void* self);
} TestStudioTable;

// The entry of the plugin `c-studio`, a plugin of the engine written in C11 that adds one entry to each registry of what text, images and editors show: the icon `studio-badge` and the effect `[lift]` of rich text, the image `studio/badge.png` of the app, the theme `studio`, the theme `light` with an accent of its own, the editor of the property `gain`, a slider of percents, the view `label` of the videos in file previews, and the format of the vector images `.badge`, which also reads the SVG documents in place of the engine and shows any of them as a red picture of 20 by 10 units.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_studio(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
