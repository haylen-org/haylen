#include "BuilderPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/contract/c/HaylenScenes.h"

// What the plugin keeps for one engine: the service that it provides and the services that it requires.
typedef struct BuilderState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[3];
    HaylenObject types;
    HaylenObject trees;
    HaylenObject scenes;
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

    if (result == HAYLEN_RESULT_OK) {
        result = types->read(state->types.self, instance, position, &place, error);
    }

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

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_builder(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestBuilderTable table = {builderBuild, builderTakeApart};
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

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = builderText("c-builder");
    definition->name = builderText("Builder of C");
    definition->version = builderText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 3;
    definition->self = state;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
