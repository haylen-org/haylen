#include "GatePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

enum { GATE_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the services, the owner of its filters, the last filter with its dimension and the rule of the filters, which changes between steps alone.
typedef struct GateState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[GATE_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject worlds2D;
    HaylenObject worlds3D;
    HaylenOwner owner;
    HaylenHandle filter;
    TestGateDimension dimension;
    HaylenHandle ghost;
    float restitution;
} GateState;

static HaylenString gateText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The threads of a step ask the filter at once, so it only reads.
static bool gateValidate(void* self, HaylenHandle first, HaylenHandle second) {
    const GateState* state = (const GateState*)self;
    return first != state->ghost && second != state->ghost;
}

static HaylenResult gateAdjust2D(void* self, const HaylenPhysics2DContactFilter2DContact* contact, const HaylenPhysics2DContactFilter2DContactMaterial* material, HaylenPhysics2DContactFilter2DContactMaterial* result, HaylenError* error) {
    (void)contact;
    (void)error;
    *result = *material;
    result->restitution = ((const GateState*)self)->restitution;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gateAdjust3D(void* self, const HaylenPhysics3DContactFilter3DContact* contact, const HaylenPhysics3DContactFilter3DContactMaterial* material, HaylenPhysics3DContactFilter3DContactMaterial* result, HaylenError* error) {
    (void)contact;
    (void)error;
    *result = *material;
    result->restitution = ((const GateState*)self)->restitution;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gateGuard2D(GateState* state, uint64_t tree, HaylenError* error) {
    static const HaylenPhysics2DContactFilter2DTable filterTable = {gateValidate, gateAdjust2D};
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds2D.table;
    const HaylenObject filter = {&filterTable, state};
    HaylenHandle world = 0;
    const HaylenResult result = worlds->getOfTree(state->worlds2D.self, tree, &world, error);
    return result == HAYLEN_RESULT_OK ? worlds->addContactFilter(state->worlds2D.self, world, filter, state->owner, &state->filter, error) : result;
}

static HaylenResult gateGuard3D(GateState* state, uint64_t tree, HaylenError* error) {
    static const HaylenPhysics3DContactFilter3DTable filterTable = {gateValidate, gateAdjust3D};
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds3D.table;
    const HaylenObject filter = {&filterTable, state};
    HaylenHandle world = 0;
    const HaylenResult result = worlds->getOfTree(state->worlds3D.self, tree, &world, error);
    return result == HAYLEN_RESULT_OK ? worlds->addContactFilter(state->worlds3D.self, world, filter, state->owner, &state->filter, error) : result;
}

static HaylenResult gateGuard(void* self, TestGateDimension dimension, uint64_t tree, HaylenHandle ghost, float restitution, HaylenError* error) {
    GateState* state = (GateState*)self;
    state->dimension = dimension;
    state->ghost = ghost;
    state->restitution = restitution;
    return dimension == TEST_GATE_DIMENSION_2D ? gateGuard2D(state, tree, error) : gateGuard3D(state, tree, error);
}

static HaylenResult gateOpen(void* self, HaylenError* error) {
    const GateState* state = (const GateState*)self;
    if (state->dimension == TEST_GATE_DIMENSION_2D) {
        return ((const HaylenPhysics2DWorlds2DTable*)state->worlds2D.table)->removeContactFilter(state->worlds2D.self, state->filter, error);
    }

    return ((const HaylenPhysics3DWorlds3DTable*)state->worlds3D.table)->removeContactFilter(state->worlds3D.self, state->filter, error);
}

static HaylenResult gateStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    GateState* state = (GateState*)self;
    HaylenCoreLifetimesOptions options;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->create(state->lifetimes.self, &options, &state->owner, error);
}

static void gateStop(void* self) {
    const GateState* state = (const GateState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
}

static void gateRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `gateRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_gate(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestGateTable table = {gateGuard, gateOpen};
    GateState* state = (GateState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = gateText(TEST_GATE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = gateText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = gateText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[1].resolved = &state->worlds2D;
    state->requirements[2].service = gateText(HAYLEN_PHYSICS3D_WORLDS3D_SERVICE);
    state->requirements[2].resolved = &state->worlds3D;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = gateText("c-gate");
    definition->name = gateText("Gate of C");
    definition->version = gateText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = GATE_REQUIREMENTS;
    definition->self = state;
    definition->start = gateStart;
    definition->stop = gateStop;
    definition->release = gateRelease;
    return HAYLEN_RESULT_OK;
}
