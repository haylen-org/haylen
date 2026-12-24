#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-shade`, a plugin of the engine written in C11 that adds the effect of 3D views `shade` through the contract alone. The effect lets a quarter of the light of the sky reach every surface, which it writes into the occlusion image of the view in a pass of its own on the device that draws the app.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_shade(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
