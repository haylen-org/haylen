#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-packed-points`, a plugin of the engine written in C11 that reads the glTF extension `TEST_packed_points` through the contract alone. The data of the extension names in `bufferView` the points of a primitive packed as three signed bytes of `scale` meters each, which the plugin unpacks into the accessor of the positions of the primitive, and it leaves the number of the points in the place of the data.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_packed_points(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
