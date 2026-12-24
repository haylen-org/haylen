#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-panel`, a plugin of the engine written in C11 that shows a panel of its own through `haylen.ui.Guis` alone. A click on its button `signIn` changes the text of the label `status` and puts a button `close` into the node `more`, which unmounts the panel while its listener runs.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_panel(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
