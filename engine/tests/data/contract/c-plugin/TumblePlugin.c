#include "TumblePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"

enum { TUMBLE_REQUIREMENTS = 4 };

// What the plugin keeps for one engine, which its definition points to.
typedef struct TumbleState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[TUMBLE_REQUIREMENTS];
    HaylenObject bodies;
    HaylenObject lifetimes;
    HaylenObject ragdolls;
    HaylenObject worlds;
    HaylenOwner owner;
} TumbleState;

static HaylenString tumbleText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult tumbleFindWorld(const TumbleState* state, uint64_t tree, HaylenHandle* world, HaylenError* error) {
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    return worlds->getOfTree(state->worlds.self, tree, world, error);
}

static HaylenResult tumbleDrop(void* self, uint64_t tree, HaylenVec2 position, HaylenHandle* ragdoll, HaylenError* error) {
    const TumbleState* state = (const TumbleState*)self;
    const HaylenPhysics2DRagdolls2DTable* ragdolls = (const HaylenPhysics2DRagdolls2DTable*)state->ragdolls.table;
    HaylenPhysics2DRagdolls2DOptions options;
    HaylenHandle world = 0;
    const HaylenResult result = tumbleFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    ragdolls->getDefaultOptions(state->ragdolls.self, &options);
    options.position = position;
    return ragdolls->add(state->ragdolls.self, world, state->owner, &options, ragdoll, error);
}

// Gives every part of a figure that it still has the same velocity.
static HaylenResult tumbleThrow(const TumbleState* state, HaylenHandle world, HaylenHandle ragdoll, HaylenVec2 velocity, HaylenError* error) {
    const HaylenPhysics2DBodies2DTable* bodies = (const HaylenPhysics2DBodies2DTable*)state->bodies.table;
    const HaylenPhysics2DRagdolls2DTable* ragdolls = (const HaylenPhysics2DRagdolls2DTable*)state->ragdolls.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (uint32_t part = HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_HEAD; result == HAYLEN_RESULT_OK && part <= HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_LOWER_LEG_RIGHT; ++part) {
        HaylenPhysics2DRagdolls2DPartState found;
        result = ragdolls->getPart(state->ragdolls.self, world, ragdoll, part, &found, error);
        if (result == HAYLEN_RESULT_OK && found.body != 0) {
            result = bodies->setLinearVelocity(state->bodies.self, world, found.body, velocity, error);
        }
    }

    return result;
}

static HaylenResult tumbleHurl(void* self, uint64_t tree, HaylenHandle body, HaylenVec2 velocity, HaylenHandle* ragdoll, HaylenError* error) {
    const TumbleState* state = (const TumbleState*)self;
    const HaylenPhysics2DRagdolls2DTable* ragdolls = (const HaylenPhysics2DRagdolls2DTable*)state->ragdolls.table;
    HaylenHandle world = 0;
    HaylenResult result = tumbleFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = ragdolls->findOfBody(state->ragdolls.self, world, body, ragdoll, error);
    if (result != HAYLEN_RESULT_OK || *ragdoll == 0) {
        return result;
    }

    return tumbleThrow(state, world, *ragdoll, velocity, error);
}

static void tumbleLeave(void* self) {
    TumbleState* state = (TumbleState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult tumbleStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    TumbleState* state = (TumbleState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void tumbleRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tumble(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestTumbleTable table = {tumbleDrop, tumbleHurl, tumbleLeave};
    TumbleState* state = (TumbleState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = tumbleText(TEST_TUMBLE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = tumbleText(HAYLEN_PHYSICS2D_BODIES2D_SERVICE);
    state->requirements[0].resolved = &state->bodies;
    state->requirements[1].service = tumbleText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[1].resolved = &state->lifetimes;
    state->requirements[2].service = tumbleText(HAYLEN_PHYSICS2D_RAGDOLLS2D_SERVICE);
    state->requirements[2].resolved = &state->ragdolls;
    state->requirements[3].service = tumbleText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[3].resolved = &state->worlds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = tumbleText("c-tumble");
    definition->name = tumbleText("Tumbles of C");
    definition->version = tumbleText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = TUMBLE_REQUIREMENTS;
    definition->self = state;
    definition->start = tumbleStart;
    definition->stop = tumbleLeave;
    definition->release = tumbleRelease;
    return HAYLEN_RESULT_OK;
}
