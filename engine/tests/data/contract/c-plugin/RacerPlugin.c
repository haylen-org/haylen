#include "RacerPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

enum { RACER_REQUIREMENTS = 4, RACER_WHEELS = 4, RACER_CARS = 8 };

// What the plugin keeps for one engine, which its definition points to: the list holds the cars that the last call found.
typedef struct RacerState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[RACER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject shapes;
    HaylenObject vehicles;
    HaylenObject worlds;
    HaylenOwner owner;
    HaylenHandle cars[RACER_CARS];
    uint32_t count;
} RacerState;

static HaylenString racerText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult racerFindWorld(const RacerState* state, uint64_t tree, HaylenHandle* world, HaylenError* error) {
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    return worlds->getOfTree(state->worlds.self, tree, world, error);
}

static HaylenResult racerMakeChassis(const RacerState* state, HaylenHandle* shape, HaylenError* error) {
    const HaylenPhysics3DShapes3DTable* shapes = (const HaylenPhysics3DShapes3DTable*)state->shapes.table;
    HaylenPhysics3DBackend3DShapeSettings settings;
    memset(&settings, 0, sizeof settings);
    settings.header.type = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE;
    settings.kind = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_BOX;
    settings.density = 1000.0F;
    settings.size.x = 1.8F;
    settings.size.y = 0.6F;
    settings.size.z = 4.0F;
    return shapes->create(state->shapes.self, state->owner, &settings, shape, error);
}

// Adds a car that faces negative z, whose front wheels come first, steer and drive, and whose other options stay at their defaults.
static HaylenResult racerEnter(void* self, uint64_t tree, HaylenVec3 position, HaylenError* error) {
    const RacerState* state = (const RacerState*)self;
    const HaylenPhysics3DVehicles3DTable* vehicles = (const HaylenPhysics3DVehicles3DTable*)state->vehicles.table;
    HaylenPhysics3DWheeledVehicleMotion3DWheel wheels[RACER_WHEELS];
    HaylenPhysics3DVehicles3DWheeledOptions options;
    HaylenHandle world = 0;
    HaylenHandle car = 0;
    HaylenResult result = racerFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    vehicles->getDefaultWheeledOptions(state->vehicles.self, &options);
    for (int index = 0; index < RACER_WHEELS; ++index) {
        wheels[index] = options.wheels[0];
        wheels[index].position.x = index % 2 == 0 ? -0.9F : 0.9F;
        wheels[index].position.y = -0.3F;
        wheels[index].position.z = index < 2 ? -1.4F : 1.4F;
        wheels[index].maxSteerAngle = index < 2 ? 0.5F : 0.0F;
    }

    options.wheels = wheels;
    options.wheelsCount = RACER_WHEELS;
    options.antiRollBarsCount = 0;
    options.position = position;
    result = racerMakeChassis(state, &options.shape, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return vehicles->addWheeled(state->vehicles.self, world, state->owner, &options, &car, error);
}

static void racerCollect(void* user, const void* item) {
    RacerState* state = (RacerState*)user;
    if (state->count < RACER_CARS) {
        state->cars[state->count] = ((const HaylenPhysics3DVehicles3DVehicleEntry*)item)->vehicle;
        ++state->count;
    }
}

static HaylenResult racerRace(void* self, uint64_t tree, float throttle, uint32_t* driven, HaylenError* error) {
    RacerState* state = (RacerState*)self;
    const HaylenPhysics3DVehicles3DTable* vehicles = (const HaylenPhysics3DVehicles3DTable*)state->vehicles.table;
    const HaylenSink sink = {racerCollect, state};
    HaylenHandle world = 0;
    HaylenResult result = racerFindWorld(state, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->count = 0;
    result = vehicles->listVehicles(state->vehicles.self, world, sink, error);
    for (uint32_t index = 0; result == HAYLEN_RESULT_OK && index < state->count; ++index) {
        HaylenPhysics3DVehicles3DInput input;
        result = vehicles->getInput(state->vehicles.self, world, state->cars[index], &input, error);
        if (result == HAYLEN_RESULT_OK) {
            input.forward = throttle;
            result = vehicles->setInput(state->vehicles.self, world, state->cars[index], &input, error);
        }
    }

    *driven = state->count;
    return result;
}

static void racerLeave(void* self) {
    RacerState* state = (RacerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult racerStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    RacerState* state = (RacerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void racerRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_racer(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestRacerTable table = {racerEnter, racerRace, racerLeave};
    RacerState* state = (RacerState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = racerText(TEST_RACER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = racerText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = racerText(HAYLEN_PHYSICS3D_SHAPES3D_SERVICE);
    state->requirements[1].resolved = &state->shapes;
    state->requirements[2].service = racerText(HAYLEN_PHYSICS3D_VEHICLES3D_SERVICE);
    state->requirements[2].resolved = &state->vehicles;
    state->requirements[3].service = racerText(HAYLEN_PHYSICS3D_WORLDS3D_SERVICE);
    state->requirements[3].resolved = &state->worlds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = racerText("c-racer");
    definition->name = racerText("Racer of C");
    definition->version = racerText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = RACER_REQUIREMENTS;
    definition->self = state;
    definition->start = racerStart;
    definition->stop = racerLeave;
    definition->release = racerRelease;
    return HAYLEN_RESULT_OK;
}
