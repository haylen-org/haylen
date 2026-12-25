#include "WalkerPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"

enum { WALKER_REQUIREMENTS = 4 };

// What the plugin keeps for one engine, which its definition points to.
typedef struct WalkerState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[WALKER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject worlds;
    HaylenObject characters;
    HaylenObject shapes;
    HaylenOwner owner;
    HaylenHandle character;
    HaylenVec2 velocity;
    float speed;
} WalkerState;

static HaylenString walkerText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Moves the character once in each step, and stops its fall where it lands.
static HaylenResult walkerRun(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) {
    WalkerState* state = (WalkerState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenPhysics2DCharacters2DTable* characters = (const HaylenPhysics2DCharacters2DTable*)state->characters.table;
    HaylenVec2 gravity;
    HaylenVec2 delta;
    HaylenVec2 moved;
    HaylenResult result = worlds->getGravity(state->worlds.self, world, &gravity, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->velocity.x = state->speed;
    state->velocity.y += gravity.y * deltaSeconds;
    delta.x = state->velocity.x * deltaSeconds;
    delta.y = state->velocity.y * deltaSeconds;
    result = characters->move(state->characters.self, state->character, delta, &moved, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return characters->clip(state->characters.self, state->character, state->velocity, &state->velocity, error);
}

static HaylenResult walkerSpawn(void* self, uint64_t tree, HaylenVec2 position, float speed, HaylenError* error) {
    static const HaylenPhysics2DStepHook2DTable hookTable = {walkerRun};
    WalkerState* state = (WalkerState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenPhysics2DCharacters2DTable* characters = (const HaylenPhysics2DCharacters2DTable*)state->characters.table;
    const HaylenPhysics2DShapes2DTable* shapes = (const HaylenPhysics2DShapes2DTable*)state->shapes.table;
    const HaylenObject hook = {&hookTable, state};
    HaylenPhysics2DShapes2DOptions capsule;
    HaylenPhysics2DSimulation2DCharacterOptions options;
    HaylenHandle world = 0;
    HaylenHandle shape = 0;
    HaylenHandle added = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&capsule, 0, sizeof capsule);
    capsule.header.type = HAYLEN_PHYSICS2D_SHAPES2D_OPTIONS_TYPE;
    capsule.kind = HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_CAPSULE;
    capsule.radius = 12.0F;
    capsule.first.y = -12.0F;
    capsule.second.y = 12.0F;
    result = shapes->create(state->shapes.self, state->owner, &capsule, &shape, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_CHARACTER_OPTIONS_TYPE;
    options.position = position;
    options.shape = shape;
    options.maxSlopeAngle = 0.87F;
    options.stepHeight = 10.0F;
    options.floorDistance = 8.0F;
    options.filter.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_FILTER_TYPE;
    options.filter.category = 1;
    options.filter.mask = UINT32_MAX;
    result = characters->create(state->characters.self, world, state->owner, &options, &state->character, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->speed = speed;
    return worlds->addStepHook(state->worlds.self, world, HAYLEN_PHYSICS2D_WORLDS2D_STEP_PHASE_BEFORE, hook, state->owner, &added, error);
}

static HaylenResult walkerGetPlace(void* self, HaylenVec2* position, bool* grounded, HaylenError* error) {
    const WalkerState* state = (const WalkerState*)self;
    const HaylenPhysics2DCharacters2DTable* characters = (const HaylenPhysics2DCharacters2DTable*)state->characters.table;
    HaylenPhysics2DCharacterMotion2DState found;
    const HaylenResult result = characters->getState(state->characters.self, state->character, &found, error);
    if (result == HAYLEN_RESULT_OK) {
        *position = found.position;
        *grounded = found.grounded;
    }

    return result;
}

static void walkerLeave(void* self) {
    WalkerState* state = (WalkerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult walkerStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    WalkerState* state = (WalkerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void walkerRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_walker(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestWalkerTable table = {walkerSpawn, walkerGetPlace, walkerLeave};
    WalkerState* state = (WalkerState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = walkerText(TEST_WALKER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = walkerText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = walkerText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[1].resolved = &state->worlds;
    state->requirements[2].service = walkerText(HAYLEN_PHYSICS2D_CHARACTERS2D_SERVICE);
    state->requirements[2].resolved = &state->characters;
    state->requirements[3].service = walkerText(HAYLEN_PHYSICS2D_SHAPES2D_SERVICE);
    state->requirements[3].resolved = &state->shapes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = walkerText("c-walker");
    definition->name = walkerText("Walkers of C");
    definition->version = walkerText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = WALKER_REQUIREMENTS;
    definition->self = state;
    definition->start = walkerStart;
    definition->stop = walkerLeave;
    definition->release = walkerRelease;
    return HAYLEN_RESULT_OK;
}
