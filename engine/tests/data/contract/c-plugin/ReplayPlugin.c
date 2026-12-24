#include "ReplayPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

// The services that the plugin requires, and the steps that a replay plays twice.
enum { REPLAYS_REQUIREMENTS = 5, REPLAYS_STEPS = 2 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires.
typedef struct ReplaysState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[REPLAYS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject stores;
    HaylenObject trees;
    HaylenObject worlds2d;
    HaylenObject worlds3d;
} ReplaysState;

// The functions that the worlds of both dimensions share.
typedef struct ReplaysWorlds {
    void* self;
    HaylenResult (*getOfTree)(void* self, uint64_t tree, HaylenHandle* result, HaylenError* error);
    HaylenResult (*step)(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error);
    HaylenResult (*makeSnapshotPart)(void* self, HaylenHandle world, HaylenOwner owner, HaylenObject* result, HaylenError* error);
} ReplaysWorlds;

static HaylenString replaysText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static ReplaysWorlds replaysGetWorlds(const ReplaysState* state, TestReplaysDimension dimension) {
    ReplaysWorlds worlds;
    if (dimension == TEST_REPLAYS_DIMENSION_2D) {
        const HaylenPhysics2DWorlds2DTable* table = (const HaylenPhysics2DWorlds2DTable*)state->worlds2d.table;
        worlds.self = state->worlds2d.self;
        worlds.getOfTree = table->getOfTree;
        worlds.step = table->step;
        worlds.makeSnapshotPart = table->makeSnapshotPart;
    } else {
        const HaylenPhysics3DWorlds3DTable* table = (const HaylenPhysics3DWorlds3DTable*)state->worlds3d.table;
        worlds.self = state->worlds3d.self;
        worlds.getOfTree = table->getOfTree;
        worlds.step = table->step;
        worlds.makeSnapshotPart = table->makeSnapshotPart;
    }

    return worlds;
}

// Adds the parts of the world and of the tree to the store under the owner of the replay.
static HaylenResult replaysAddParts(const ReplaysState* state, const ReplaysWorlds* worlds, HaylenHandle store, HaylenHandle world, uint64_t tree, HaylenOwner owner, HaylenError* error) {
    const HaylenCoreSnapshotStoresTable* stores = (const HaylenCoreSnapshotStoresTable*)state->stores.table;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    HaylenObject part;
    HaylenHandle added = 0;
    HaylenResult result = worlds->makeSnapshotPart(worlds->self, world, owner, &part, error);
    if (result == HAYLEN_RESULT_OK) {
        result = stores->add(state->stores.self, store, replaysText("physics"), part, owner, &added, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = trees->makeSnapshotPart(state->trees.self, tree, owner, &part, error);
    }

    return result == HAYLEN_RESULT_OK ? stores->add(state->stores.self, store, replaysText("tree"), part, owner, &added, error) : result;
}

// Saves the state before the first step and after each one, and answers the hash after the last one.
static HaylenResult replaysPlay(const ReplaysState* state, const ReplaysWorlds* worlds, HaylenHandle store, HaylenHandle world, uint64_t* hash, HaylenError* error) {
    const HaylenCoreSnapshotStoresTable* stores = (const HaylenCoreSnapshotStoresTable*)state->stores.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (uint64_t step = 1; step <= REPLAYS_STEPS && result == HAYLEN_RESULT_OK; ++step) {
        result = worlds->step(worlds->self, world, 1.0F / 60.0F, error);
        if (result == HAYLEN_RESULT_OK) {
            result = stores->save(state->stores.self, store, step, hash, error);
        }
    }

    return result;
}

static HaylenResult replaysReplayIn(const ReplaysState* state, const ReplaysWorlds* worlds, HaylenHandle store, uint64_t tree, HaylenOwner owner, TestReplaysHashes* hashes, HaylenError* error) {
    const HaylenCoreSnapshotStoresTable* stores = (const HaylenCoreSnapshotStoresTable*)state->stores.table;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(worlds->self, tree, &world, error);
    if (result == HAYLEN_RESULT_OK) {
        result = replaysAddParts(state, worlds, store, world, tree, owner, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = stores->save(state->stores.self, store, 0, &hashes->start, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = replaysPlay(state, worlds, store, world, &hashes->played, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = stores->restore(state->stores.self, store, 0, error);
    }

    return result == HAYLEN_RESULT_OK ? replaysPlay(state, worlds, store, world, &hashes->again, error) : result;
}

// The end of the owner lets the store and its parts go.
static HaylenResult replaysReplay(void* self, TestReplaysDimension dimension, uint64_t tree, TestReplaysHashes* hashes, HaylenError* error) {
    const ReplaysState* state = (const ReplaysState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreSnapshotStoresTable* stores = (const HaylenCoreSnapshotStoresTable*)state->stores.table;
    const ReplaysWorlds worlds = replaysGetWorlds(state, dimension);
    HaylenCoreLifetimesOptions options;
    HaylenCoreSnapshotStoresOptions kept;
    HaylenOwner owner = 0;
    HaylenHandle store = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&kept, 0, sizeof kept);
    kept.header.type = HAYLEN_CORE_SNAPSHOT_STORES_OPTIONS_TYPE;
    kept.capacity = REPLAYS_STEPS + 1;
    result = stores->create(state->stores.self, owner, &kept, &store, error);
    if (result == HAYLEN_RESULT_OK) {
        result = replaysReplayIn(state, &worlds, store, tree, owner, hashes, error);
    }

    lifetimes->end(state->lifetimes.self, owner);
    return result;
}

static void replaysRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `replaysRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_replays(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestReplaysTable table = {replaysReplay};
    ReplaysState* state = (ReplaysState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = replaysText(TEST_REPLAYS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = replaysText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = replaysText(HAYLEN_CORE_SNAPSHOT_STORES_SERVICE);
    state->requirements[1].resolved = &state->stores;
    state->requirements[2].service = replaysText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[2].resolved = &state->trees;
    state->requirements[3].service = replaysText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[3].resolved = &state->worlds2d;
    state->requirements[4].service = replaysText(HAYLEN_PHYSICS3D_WORLDS3D_SERVICE);
    state->requirements[4].resolved = &state->worlds3d;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = replaysText("c-replays");
    definition->name = replaysText("Replays of C");
    definition->version = replaysText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = REPLAYS_REQUIREMENTS;
    definition->self = state;
    definition->release = replaysRelease;
    return HAYLEN_RESULT_OK;
}
