#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-locker`, a plugin of the engine written in C11 that provides the preferences of the app from a locker of its own, which keeps each value under its whole key, as a store of a studio in the cloud does.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_locker(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
