#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the vortex of C provides.
static const char TEST_VORTEX_SERVICE[] = "test.Vortex";

// The vortex of C, one module of particles for each dimension under the name `test.vortex`, which turns, sizes and tints every particle by its options `turn`, `size` and `tint`. The call `getEmitter` returns the key of the emitter that a module changed last, or 0 before the first one.
typedef struct TestVortexTable {
    uint64_t (*getEmitter)(void* self);
} TestVortexTable;

// The entry of the plugin `c-vortex`, a plugin of the engine written in C11 whose modules of particles take options through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_vortex(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
