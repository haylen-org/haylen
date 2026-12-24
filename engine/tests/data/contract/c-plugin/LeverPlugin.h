#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-levers`, a plugin of the engine written in C11 that adds the component type `lever`, whose property `force` is how hard a node is pulled and which tells the event `pulled` with that force and the count of its pulls each time the force reaches 1.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_levers(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
