#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-markers`, a plugin of the engine written in C11 that adds a drawer to the debug drawing `goals` through the contract alone. The drawer outlines a square of two meters on the ground of every view of 3D, over the surfaces, and draws nothing into the canvases of 2D.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_markers(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
