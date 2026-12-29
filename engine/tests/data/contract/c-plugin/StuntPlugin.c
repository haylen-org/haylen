#include "StuntPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

enum { STUNT_REQUIREMENTS = 5, STUNT_BONES = 2 };

// What the plugin keeps for one engine, which its definition points to.
typedef struct StuntState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[STUNT_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject ragdolls;
    HaylenObject shapes;
    HaylenObject skeletons;
    HaylenObject worlds;
    HaylenOwner owner;
} StuntState;

static HaylenString stuntText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult stuntFindWorld(const StuntState* state, uint64_t tree, HaylenHandle* world, HaylenError* error) {
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    return worlds->getOfTree(state->worlds.self, tree, world, error);
}

// Makes a skeleton of a trunk and of a head half a meter above it.
static HaylenResult stuntMakeSkeleton(const StuntState* state, HaylenHandle* skeleton, HaylenError* error) {
    const HaylenAnimation3DSkeletons3DTable* skeletons = (const HaylenAnimation3DSkeletons3DTable*)state->skeletons.table;
    HaylenAnimation3DSkeleton3DBone bones[STUNT_BONES];
    HaylenAnimation3DSkeletons3DOptions options;
    memset(bones, 0, sizeof bones);
    for (int index = 0; index < STUNT_BONES; ++index) {
        bones[index].header.type = HAYLEN_ANIMATION3D_SKELETON3D_BONE_TYPE;
        bones[index].name = stuntText(index == 0 ? "trunk" : "head");
        bones[index].hasParent = index > 0;
        bones[index].parent = index > 0 ? (uint64_t)index - 1U : 0U;
        bones[index].rest.header.type = HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE;
        bones[index].rest.position.y = index == 0 ? 0.0F : 0.5F;
        bones[index].rest.rotation.w = 1.0F;
        bones[index].rest.scale.x = 1.0F;
        bones[index].rest.scale.y = 1.0F;
        bones[index].rest.scale.z = 1.0F;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION3D_SKELETONS3D_OPTIONS_TYPE;
    options.bones = bones;
    options.bonesCount = STUNT_BONES;
    return skeletons->create(state->skeletons.self, state->owner, &options, skeleton, error);
}

static HaylenResult stuntMakeBall(const StuntState* state, HaylenHandle* shape, HaylenError* error) {
    const HaylenPhysics3DShapes3DTable* shapes = (const HaylenPhysics3DShapes3DTable*)state->shapes.table;
    HaylenPhysics3DBackend3DShapeSettings settings;
    memset(&settings, 0, sizeof settings);
    settings.header.type = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE;
    settings.kind = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_SPHERE;
    settings.density = 1000.0F;
    settings.radius = 0.2F;
    return shapes->create(state->shapes.self, state->owner, &settings, shape, error);
}

static HaylenResult stuntDrop(void* self, uint64_t tree, HaylenVec3 position, HaylenHandle* ragdoll, HaylenError* error) {
    const StuntState* state = (const StuntState*)self;
    const HaylenPhysics3DRagdolls3DTable* ragdolls = (const HaylenPhysics3DRagdolls3DTable*)state->ragdolls.table;
    HaylenPhysics3DRagdolls3DPart parts[STUNT_BONES];
    HaylenPhysics3DRagdolls3DOptions options;
    HaylenHandle world = 0;
    HaylenHandle ball = 0;
    HaylenResult result = stuntFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = stuntMakeBall(state, &ball, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    ragdolls->getDefaultOptions(state->ragdolls.self, &options);
    for (int index = 0; index < STUNT_BONES; ++index) {
        parts[index] = options.parts[0];
        parts[index].bone = stuntText(index == 0 ? "trunk" : "head");
        parts[index].shape = ball;
    }

    options.parts = parts;
    options.partsCount = STUNT_BONES;
    options.placement.position = position;
    result = stuntMakeSkeleton(state, &options.skeleton, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return ragdolls->add(state->ragdolls.self, world, state->owner, &options, ragdoll, error);
}

static HaylenResult stuntKnock(void* self, uint64_t tree, HaylenHandle body, HaylenHandle* ragdoll, HaylenError* error) {
    const StuntState* state = (const StuntState*)self;
    const HaylenPhysics3DRagdolls3DTable* ragdolls = (const HaylenPhysics3DRagdolls3DTable*)state->ragdolls.table;
    HaylenHandle world = 0;
    HaylenResult result = stuntFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = ragdolls->findOfBody(state->ragdolls.self, world, body, ragdoll, error);
    if (result != HAYLEN_RESULT_OK || *ragdoll == 0) {
        return result;
    }

    return ragdolls->makeDynamic(state->ragdolls.self, world, *ragdoll, error);
}

static void stuntLeave(void* self) {
    StuntState* state = (StuntState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult stuntStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    StuntState* state = (StuntState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void stuntRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_stunt(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestStuntTable table = {stuntDrop, stuntKnock, stuntLeave};
    StuntState* state = (StuntState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = stuntText(TEST_STUNT_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = stuntText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = stuntText(HAYLEN_PHYSICS3D_RAGDOLLS3D_SERVICE);
    state->requirements[1].resolved = &state->ragdolls;
    state->requirements[2].service = stuntText(HAYLEN_PHYSICS3D_SHAPES3D_SERVICE);
    state->requirements[2].resolved = &state->shapes;
    state->requirements[3].service = stuntText(HAYLEN_ANIMATION3D_SKELETONS3D_SERVICE);
    state->requirements[3].resolved = &state->skeletons;
    state->requirements[4].service = stuntText(HAYLEN_PHYSICS3D_WORLDS3D_SERVICE);
    state->requirements[4].resolved = &state->worlds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = stuntText("c-stunt");
    definition->name = stuntText("Stunts of C");
    definition->version = stuntText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = STUNT_REQUIREMENTS;
    definition->self = state;
    definition->start = stuntStart;
    definition->stop = stuntLeave;
    definition->release = stuntRelease;
    return HAYLEN_RESULT_OK;
}
