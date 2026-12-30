#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The name under which the depot adds its transport, its matchmaker and its authenticator, each to its own registry of the network.
static const char TEST_DEPOT_NAME[] = "c-depot.Online";

// The entry of the plugin `c-depot`, a plugin of the process written in C11 that stands for the client of a store: it starts once in the process, and its part of each engine requires the registries of the network as services of the engine and adds its transport, its matchmaker and its authenticator to them. Each of the three refuses every call, since no store runs behind it.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_depot_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
