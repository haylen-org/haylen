#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the replays of C provide.
static const char TEST_REPLAYS_SERVICE[] = "test.Replays";

// The dimension of the physics world that a replay plays.
typedef enum TestReplaysDimension {
    TEST_REPLAYS_DIMENSION_2D = 0,
    TEST_REPLAYS_DIMENSION_3D = 1,
} TestReplaysDimension;

// The hashes of a replay: of the start, of the step where it turned back and of the same step once it played again.
typedef struct TestReplaysHashes {
    uint64_t start;
    uint64_t played;
    uint64_t again;
} TestReplaysHashes;

// The replays of C. The call `replay` saves the tree and the physics world of a world of nodes in a store of its own, steps the world twice, takes both back by those two steps and plays them again, as a network model does once a late command arrived.
typedef struct TestReplaysTable {
    HaylenResult (*replay)(void* self, TestReplaysDimension dimension, uint64_t tree, TestReplaysHashes* hashes, HaylenError* error);
} TestReplaysTable;

// The entry of the plugin `c-replays`, a plugin of the engine written in C11 that rolls the worlds of the app back through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_replays(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
