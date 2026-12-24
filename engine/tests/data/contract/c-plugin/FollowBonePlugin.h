#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-follow-bone`, a plugin of the engine written in C11 that adds the kind of skeleton modifier `c-follow-bone.follow` through the contract alone. The kind moves the `bone` of its description toward the target by `speed` meters per second, from where the clips held it at first, and keeps where the bone came to between the updates.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_follow_bone(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
