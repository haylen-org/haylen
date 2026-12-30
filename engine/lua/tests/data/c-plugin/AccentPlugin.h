#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entries of the plugins `c-offset` and `c-double`, plugins of the engine written in C11 that each stand in front of the Lua module `haylen.math` and change its `lerp` alone: the first adds one to what the function under it answers, and the second doubles it.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_offset(const HaylenKernel* kernel, HaylenPluginDefinition* definition);
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_double(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
