#include "KartPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"

enum { KART_REQUIREMENTS = 3, KART_CARS = 8 };

// What the plugin keeps for one engine, which its definition points to: the list holds the cars that the last call found.
typedef struct KartState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[KART_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject vehicles;
    HaylenObject worlds;
    HaylenOwner owner;
    HaylenHandle cars[KART_CARS];
    uint32_t count;
} KartState;

static HaylenString kartText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult kartFindWorld(const KartState* state, uint64_t tree, HaylenHandle* world, HaylenError* error) {
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    return worlds->getOfTree(state->worlds.self, tree, world, error);
}

// Adds a car whose options stay at their defaults besides its place and its wide steering.
static HaylenResult kartEnter(void* self, uint64_t tree, HaylenVec2 position, HaylenError* error) {
    const KartState* state = (const KartState*)self;
    const HaylenPhysics2DVehicles2DTable* vehicles = (const HaylenPhysics2DVehicles2DTable*)state->vehicles.table;
    HaylenPhysics2DVehicles2DTopDownOptions options;
    HaylenHandle world = 0;
    HaylenHandle car = 0;
    const HaylenResult result = kartFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    vehicles->getDefaultTopDownOptions(state->vehicles.self, &options);
    options.position = position;
    options.maxSteerAngle = 0.8F;
    return vehicles->addTopDown(state->vehicles.self, world, state->owner, &options, &car, error);
}

static void kartCollect(void* user, const void* item) {
    KartState* state = (KartState*)user;
    if (state->count < KART_CARS) {
        state->cars[state->count] = ((const HaylenPhysics2DVehicles2DVehicleEntry*)item)->vehicle;
        ++state->count;
    }
}

static HaylenResult kartRace(void* self, uint64_t tree, float throttle, float steering, uint32_t* driven, HaylenError* error) {
    KartState* state = (KartState*)self;
    const HaylenPhysics2DVehicles2DTable* vehicles = (const HaylenPhysics2DVehicles2DTable*)state->vehicles.table;
    const HaylenSink sink = {kartCollect, state};
    HaylenHandle world = 0;
    HaylenResult result = kartFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->count = 0;
    result = vehicles->listVehicles(state->vehicles.self, world, sink, error);
    for (uint32_t index = 0; result == HAYLEN_RESULT_OK && index < state->count; ++index) {
        HaylenPhysics2DVehicles2DInput input;
        result = vehicles->getInput(state->vehicles.self, world, state->cars[index], &input, error);
        if (result == HAYLEN_RESULT_OK) {
            input.forward = throttle;
            input.right = steering;
            result = vehicles->setInput(state->vehicles.self, world, state->cars[index], &input, error);
        }
    }

    *driven = state->count;
    return result;
}

static void kartLeave(void* self) {
    KartState* state = (KartState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult kartStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    KartState* state = (KartState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void kartRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_kart(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestKartTable table = {kartEnter, kartRace, kartLeave};
    KartState* state = (KartState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = kartText(TEST_KART_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = kartText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = kartText(HAYLEN_PHYSICS2D_VEHICLES2D_SERVICE);
    state->requirements[1].resolved = &state->vehicles;
    state->requirements[2].service = kartText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[2].resolved = &state->worlds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = kartText("c-kart");
    definition->name = kartText("Karts of C");
    definition->version = kartText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = KART_REQUIREMENTS;
    definition->self = state;
    definition->start = kartStart;
    definition->stop = kartLeave;
    definition->release = kartRelease;
    return HAYLEN_RESULT_OK;
}
