#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-board`, a plugin of the engine written in C11 that runs a scoreboard on a second screen. It opens an output on each display that connects, mounts a GUI on it once `outputShown` tells that it shows, and counts the presses of its button `add` in the label `score`.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_board(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
