#include "BuilderPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "NotesPlugin.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/contract/c/HaylenScenes.h"

// What the plugin keeps for one engine: the service that it provides and the services that it requires.
typedef struct BuilderState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[6];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject trees;
    HaylenObject scenes;
    HaylenObject prefabs;
    HaylenObject kinds;
    HaylenOwner owner;
    bool jammed;
} BuilderState;

static HaylenString builderText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenString builderListener(uint32_t dimension) {
    return builderText(dimension == 2 ? "listener2d" : "listener3d");
}

// Reads the place of the node under its parent through its registered type, moves it to the right and writes it back.
static HaylenResult builderMove(const BuilderState* state, uint64_t tree, uint64_t node, float distance, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    HaylenInstance instance;
    HaylenVariant place;
    uint32_t position = 0;
    HaylenResult result = trees->getNode(state->trees.self, tree, node, &instance, error);
    if (result == HAYLEN_RESULT_OK) {
        result = types->findProperty(state->types.self, instance.type, builderText("position"), &position, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = types->read(state->types.self, instance, position, &place, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    if (place.kind == HAYLEN_VARIANT_VEC2) {
        place.value.vec2.x += distance;
    } else {
        place.value.vec3.x += distance;
    }

    return types->write(state->types.self, instance, position, place, error);
}

static HaylenResult builderBuild(void* self, TestBuilderTank* tank, HaylenError* error) {
    const BuilderState* state = (const BuilderState*)self;
    const HaylenScenesScenesTable* scenes = (const HaylenScenesScenesTable*)state->scenes.table;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const HaylenString listener = builderListener(tank->dimension);
    HaylenVariant value;
    HaylenResult result = scenes->getTree(state->scenes.self, 0, tank->dimension, &tank->tree, error);
    if (result == HAYLEN_RESULT_OK) {
        result = trees->add(state->trees.self, tank->tree, 0, builderText("Hull"), &tank->hull, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = trees->add(state->trees.self, tank->tree, tank->hull, builderText("Turret"), &tank->turret, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = builderMove(state, tank->tree, tank->hull, 3.0F, error);
    }

    memset(&value, 0, sizeof value);
    if (result == HAYLEN_RESULT_OK) {
        result = trees->addComponent(state->trees.self, tank->tree, tank->turret, listener, value, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    value.kind = HAYLEN_VARIANT_BOOL;
    value.value.boolean = false;
    return trees->setComponentProperty(state->trees.self, tank->tree, tank->turret, listener, builderText("doppler"), value, error);
}

// The turret is found by its path, as a plugin that kept no key does.
static HaylenResult builderTakeApart(void* self, const TestBuilderTank* tank, HaylenError* error) {
    const BuilderState* state = (const BuilderState*)self;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    HaylenNodesTreesParentOptions root;
    uint64_t turret = 0;
    HaylenResult result = trees->find(state->trees.self, tank->tree, 0, builderText("Hull/Turret"), &turret, error);
    if (result == HAYLEN_RESULT_OK) {
        result = trees->removeComponent(state->trees.self, tank->tree, turret, builderListener(tank->dimension), error);
    }

    memset(&root, 0, sizeof root);
    root.header.type = HAYLEN_NODES_TREES_PARENT_OPTIONS_TYPE;
    root.keepWorld = true;
    if (result == HAYLEN_RESULT_OK) {
        result = trees->setParent(state->trees.self, tank->tree, turret, &root, error);
    }

    return result == HAYLEN_RESULT_OK ? trees->destroy(state->trees.self, tank->tree, tank->hull, error) : result;
}

static HaylenResult convoyCheck(void* self, HaylenVariant options, HaylenError* error) {
    (void)self;
    if (options.kind == HAYLEN_VARIANT_MAP && options.value.map.count == 0) {
        return HAYLEN_RESULT_OK;
    }

    error->write(error->user, builderText("A convoy takes no options."), builderText(""));
    return HAYLEN_RESULT_INVALID;
}

static HaylenResult convoyGetDimension(void* self, const HaylenNodesPrefabKindSource* source, uint32_t* result, HaylenError* error) {
    (void)self;
    (void)source;
    (void)error;
    *result = 2;
    return HAYLEN_RESULT_OK;
}

// The tanks follow each other 10 units apart.
static HaylenResult convoyBuild(void* self, const HaylenNodesPrefabKindSource* source, const HaylenNodesPrefabKindTarget* target, uint64_t* result, HaylenError* error) {
    const BuilderState* state = (const BuilderState*)self;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const TestNote* note = (const TestNote*)source->asset.pointer;
    HaylenResult outcome = trees->add(state->trees.self, target->tree, target->parent, builderText("Convoy"), result, error);
    int64_t place = 0;
    if (outcome == HAYLEN_RESULT_OK && state->jammed) {
        error->write(error->user, builderText("The convoy is jammed."), builderText(""));
        return HAYLEN_RESULT_FAILED;
    }

    for (place = 0; place < note->lines && outcome == HAYLEN_RESULT_OK; ++place) {
        uint64_t tank = 0;
        outcome = trees->add(state->trees.self, target->tree, *result, builderText("Tank"), &tank, error);
        if (outcome == HAYLEN_RESULT_OK) {
            outcome = builderMove(state, target->tree, tank, 10.0F * (float)place, error);
        }
    }

    return outcome;
}

static HaylenResult levelBuilt(void* user, const HaylenStruct* arguments, HaylenError* error) {
    TestBuilderLevel* level = (TestBuilderLevel*)user;
    const HaylenNodesPrefabsBuilt* built = (const HaylenNodesPrefabsBuilt*)arguments;
    (void)error;
    ++level->answers;
    level->outcome = built->outcome;
    level->root = built->root;
    return HAYLEN_RESULT_OK;
}

static HaylenResult builderRaise(void* self, uint64_t tree, const char* path, TestBuilderLevel* level, HaylenError* error) {
    const BuilderState* state = (const BuilderState*)self;
    const HaylenNodesPrefabsTable* prefabs = (const HaylenNodesPrefabsTable*)state->prefabs.table;
    HaylenNodesPrefabsInstance instance;
    HaylenCallback built = {levelBuilt, NULL, NULL};
    built.user = level;
    memset(&instance, 0, sizeof instance);
    instance.header.type = HAYLEN_NODES_PREFABS_INSTANCE_TYPE;
    instance.path = builderText(path);
    return prefabs->instantiateAsync(state->prefabs.self, tree, &instance, 0, built, &level->build, error);
}

static HaylenResult builderGiveUp(void* self, const TestBuilderLevel* level, HaylenError* error) {
    const BuilderState* state = (const BuilderState*)self;
    return ((const HaylenNodesPrefabsTable*)state->prefabs.table)->cancel(state->prefabs.self, level->build, error);
}

static void builderJam(void* self, bool jammed) {
    ((BuilderState*)self)->jammed = jammed;
}

static HaylenResult builderMakeOwner(BuilderState* state, HaylenError* error) {
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
}

static HaylenResult builderStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenNodesPrefabKindTable convoyTable = {convoyCheck, convoyGetDimension, convoyBuild};
    BuilderState* state = (BuilderState*)self;
    HaylenObject convoy;
    HaylenHandle added = 0;
    const HaylenResult owned = builderMakeOwner(state, error);
    (void)kernel;
    if (owned != HAYLEN_RESULT_OK) {
        return owned;
    }

    convoy.table = &convoyTable;
    convoy.self = state;
    return ((const HaylenNodesPrefabKindsTable*)state->kinds.table)->add(state->kinds.self, builderText("c-notes.note"), convoy, state->owner, &added, error);
}

static void builderStop(void* self) {
    const BuilderState* state = (const BuilderState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_builder(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestBuilderTable table = {builderBuild, builderTakeApart, builderRaise, builderGiveUp, builderJam};
    BuilderState* state = (BuilderState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = builderText(TEST_BUILDER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = builderText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[0].resolved = &state->types;
    state->requirements[1].service = builderText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[1].resolved = &state->trees;
    state->requirements[2].service = builderText(HAYLEN_SCENES_SCENES_SERVICE);
    state->requirements[2].resolved = &state->scenes;
    state->requirements[3].service = builderText(HAYLEN_NODES_PREFABS_SERVICE);
    state->requirements[3].resolved = &state->prefabs;
    state->requirements[4].service = builderText(HAYLEN_NODES_PREFAB_KINDS_SERVICE);
    state->requirements[4].resolved = &state->kinds;
    state->requirements[5].service = builderText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[5].resolved = &state->lifetimes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = builderText("c-builder");
    definition->name = builderText("Builder of C");
    definition->version = builderText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 6;
    definition->self = state;
    definition->start = builderStart;
    definition->stop = builderStop;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
