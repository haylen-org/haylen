#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the builder of C provides.
static const char TEST_BUILDER_SERVICE[] = "test.Builder";

// A tank with its dimension, 2 or 3, which its caller sets, and the keys of what the builder made.
typedef struct TestBuilderTank {
    uint32_t dimension;
    uint64_t tree;
    uint64_t hull;
    uint64_t turret;
} TestBuilderTank;

// A level that builds over frames: how many times the builder heard that its build ended, how it ended and the key of its root.
typedef struct TestBuilderLevel {
    HaylenHandle build;
    uint32_t answers;
    uint32_t outcome;
    uint64_t root;
} TestBuilderLevel;

// The builder of C, which makes a tank in the world of the scene on top, in 2D or in 3D: the node "Hull" at 3 units to the right with the node "Turret" under it, which holds the listener of the audio without its Doppler effect. Taking it apart removes the listener, moves the turret to the root and destroys the hull. It also adds the kind of prefab of the notes of the plugin `c-notes`, which builds the 2D node "Convoy" with one node "Tank" for each line of a note, and raises the prefabs of levels over frames, whose answer the level that outlives the build receives. A jammed kind fails once its root stands.
typedef struct TestBuilderTable {
    HaylenResult (*build)(void* self, TestBuilderTank* tank, HaylenError* error);
    HaylenResult (*takeApart)(void* self, const TestBuilderTank* tank, HaylenError* error);
    HaylenResult (*raise)(void* self, uint64_t tree, const char* path, TestBuilderLevel* level, HaylenError* error);
    HaylenResult (*giveUp)(void* self, const TestBuilderLevel* level, HaylenError* error);
    void (*jam)(void* self, bool jammed);
} TestBuilderTable;

// The entry of the plugin `c-builder`, a plugin of the engine written in C11 that reaches the nodes through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_builder(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
