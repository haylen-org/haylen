#include "ShelterPlugin.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

enum { SHELTER_REQUIREMENTS = 7 };

// What the plugin keeps for one engine, which its definition points to: its services, its owner, the options of its fields, the field and the occlusion of each dimension and the voice that it followed last.
typedef struct ShelterState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[SHELTER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject worlds;
    HaylenObject fields;
    HaylenObject occlusions;
    HaylenObject worlds3D;
    HaylenObject fields3D;
    HaylenObject occlusions3D;
    HaylenOwner owner;
    HaylenPhysics2DForceFields2DOptions wind;
    HaylenPhysics3DForceFields3DOptions water;
    HaylenHandle field;
    HaylenHandle field3D;
    HaylenHandle occlusion;
    HaylenHandle occlusion3D;
    HaylenHandle voice;
} ShelterState;

static HaylenString shelterText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult shelterBlow(void* self, uint64_t tree, HaylenHandle boat, HaylenError* error) {
    ShelterState* state = (ShelterState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenPhysics2DForceFields2DTable* fields = (const HaylenPhysics2DForceFields2DTable*)state->fields.table;
    const HaylenVec2 size = {4000.0F, 4000.0F};
    const HaylenVec2 hold = {400.0F, 60.0F};
    const HaylenVec2 up = {0.0F, -1.0F};
    HaylenPhysics2DForceFields2DExclusion exclusion;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&exclusion, 0, sizeof exclusion);
    exclusion.header.type = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_EXCLUSION_TYPE;
    exclusion.body = boat;
    exclusion.size = hold;
    fields->getDefaultOptions(state->fields.self, &state->wind);
    state->wind.kind = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_DIRECTIONAL;
    state->wind.size = size;
    state->wind.strength = 300.0F;
    state->wind.direction = up;
    state->wind.exclusions = &exclusion;
    state->wind.exclusionsCount = 1;
    result = fields->add(state->fields.self, world, state->owner, &state->wind, &state->field, error);
    state->wind.exclusions = NULL;
    state->wind.exclusionsCount = 0;
    return result;
}

static HaylenResult shelterFlood(void* self, uint64_t tree, HaylenHandle hull, HaylenError* error) {
    ShelterState* state = (ShelterState*)self;
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds3D.table;
    const HaylenPhysics3DForceFields3DTable* fields = (const HaylenPhysics3DForceFields3DTable*)state->fields3D.table;
    const HaylenVec3 size = {100.0F, 20.0F, 100.0F};
    const HaylenVec3 hold = {4.0F, 4.0F, 4.0F};
    HaylenPhysics3DForceFields3DExclusion exclusion;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds3D.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&exclusion, 0, sizeof exclusion);
    exclusion.header.type = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_EXCLUSION_TYPE;
    exclusion.body = hull;
    exclusion.rotation.w = 1.0F;
    exclusion.size = hold;
    fields->getDefaultOptions(state->fields3D.self, &state->water);
    state->water.kind = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_BUOYANCY;
    state->water.size = size;
    state->water.exclusions = &exclusion;
    state->water.exclusionsCount = 1;
    result = fields->add(state->fields3D.self, world, state->owner, &state->water, &state->field3D, error);
    state->water.exclusions = NULL;
    state->water.exclusionsCount = 0;
    return result;
}

static HaylenResult shelterOpen(void* self, HaylenError* error) {
    const ShelterState* state = (const ShelterState*)self;
    if (state->field3D != 0) {
        return ((const HaylenPhysics3DForceFields3DTable*)state->fields3D.table)->configure(state->fields3D.self, state->field3D, &state->water, error);
    }

    return ((const HaylenPhysics2DForceFields2DTable*)state->fields.table)->configure(state->fields.self, state->field, &state->wind, error);
}

static HaylenResult shelterMuffle(void* self, uint64_t tree, HaylenHandle voice, HaylenError* error) {
    ShelterState* state = (ShelterState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenPhysics2DSoundOcclusions2DTable* occlusions = (const HaylenPhysics2DSoundOcclusions2DTable*)state->occlusions.table;
    HaylenPhysics2DSoundOcclusions2DOptions options;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    occlusions->getDefaultOptions(state->occlusions.self, &options);
    options.direct = 0.8F;
    options.smoothing = 0.0F;
    result = occlusions->add(state->occlusions.self, world, state->owner, &options, &state->occlusion, error);
    state->voice = voice;
    return result == HAYLEN_RESULT_OK ? occlusions->addVoice(state->occlusions.self, state->occlusion, voice, error) : result;
}

static HaylenResult shelterMuffle3D(void* self, uint64_t tree, HaylenHandle voice, HaylenError* error) {
    ShelterState* state = (ShelterState*)self;
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds3D.table;
    const HaylenPhysics3DSoundOcclusions3DTable* occlusions = (const HaylenPhysics3DSoundOcclusions3DTable*)state->occlusions3D.table;
    HaylenPhysics3DSoundOcclusions3DOptions options;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds3D.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    occlusions->getDefaultOptions(state->occlusions3D.self, &options);
    options.direct = 0.8F;
    options.smoothing = 0.0F;
    result = occlusions->add(state->occlusions3D.self, world, state->owner, &options, &state->occlusion3D, error);
    state->voice = voice;
    return result == HAYLEN_RESULT_OK ? occlusions->addVoice(state->occlusions3D.self, state->occlusion3D, voice, error) : result;
}

static HaylenResult shelterGetBlocked(void* self, float* share, HaylenError* error) {
    const ShelterState* state = (const ShelterState*)self;
    if (state->occlusion3D != 0) {
        return ((const HaylenPhysics3DSoundOcclusions3DTable*)state->occlusions3D.table)->getBlocked(state->occlusions3D.self, state->occlusion3D, state->voice, share, error);
    }

    return ((const HaylenPhysics2DSoundOcclusions2DTable*)state->occlusions.table)->getBlocked(state->occlusions.self, state->occlusion, state->voice, share, error);
}

static uint32_t shelterCountBodies(void* self) {
    const ShelterState* state = (const ShelterState*)self;
    HaylenPhysics2DForceFields2DState found;
    memset(&found, 0, sizeof found);
    ((const HaylenPhysics2DForceFields2DTable*)state->fields.table)->getState(state->fields.self, state->field, &found, NULL);
    return found.bodyCount;
}

static void shelterLeave(void* self) {
    ShelterState* state = (ShelterState*)self;
    if (state->owner != 0) {
        ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult shelterStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    ShelterState* state = (ShelterState*)self;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void shelterRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_shelter(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestShelterTable table = {shelterBlow, shelterFlood, shelterOpen, shelterMuffle, shelterMuffle3D, shelterGetBlocked, shelterCountBodies, shelterLeave};
    static const char* const services[SHELTER_REQUIREMENTS] = {HAYLEN_CORE_LIFETIMES_SERVICE, HAYLEN_PHYSICS2D_WORLDS2D_SERVICE, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_SERVICE, HAYLEN_PHYSICS2D_SOUND_OCCLUSIONS2D_SERVICE, HAYLEN_PHYSICS3D_WORLDS3D_SERVICE, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_SERVICE, HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_SERVICE};
    ShelterState* state = (ShelterState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    HaylenObject* const resolved[SHELTER_REQUIREMENTS] = {&state->lifetimes, &state->worlds, &state->fields, &state->occlusions, &state->worlds3D, &state->fields3D, &state->occlusions3D};
    for (int index = 0; index < SHELTER_REQUIREMENTS; ++index) {
        state->requirements[index].service = shelterText(services[index]);
        state->requirements[index].resolved = resolved[index];
    }

    state->provisions[0].service = shelterText(TEST_SHELTER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = shelterText("c-shelter");
    definition->name = shelterText("Shelters of C");
    definition->version = shelterText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = SHELTER_REQUIREMENTS;
    definition->self = state;
    definition->start = shelterStart;
    definition->stop = shelterLeave;
    definition->release = shelterRelease;
    return HAYLEN_RESULT_OK;
}
