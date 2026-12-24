#include "BumperPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The rays of a look and the floats of a ray and of a hit.
enum { BUMPER_RAYS = 2, BUMPER_RAY_FLOATS = 7, BUMPER_HIT_FLOATS = 8 };

enum { BUMPER_REQUIREMENTS = 4 };

// What the plugin keeps for one engine, which its definition points to: the views hold the rays of a look, their hits and the bodies that they hit.
typedef struct BumperState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[BUMPER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject worlds;
    HaylenObject bodies;
    HaylenOwner owner;
    varn_dataview* rays;
    varn_dataview* hits;
    varn_dataview* found;
    uint64_t tree;
    uint64_t node;
    uint32_t bumps;
} BumperState;

static HaylenString bumperText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult bumperFindBody(const BumperState* state, HaylenPhysics3DBodies3DBodyOfNode* place, HaylenError* error) {
    const HaylenPhysics3DBodies3DTable* bodies = (const HaylenPhysics3DBodies3DTable*)state->bodies.table;
    return bodies->findOfNode(state->bodies.self, state->tree, state->node, place, error);
}

// Hears every event of a step in one list, and throws what began to touch the bumper away from it.
static HaylenResult bumperHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    BumperState* state = (BumperState*)user;
    const HaylenPhysics3DBodies3DTable* bodies = (const HaylenPhysics3DBodies3DTable*)state->bodies.table;
    const HaylenPhysics3DWorlds3DStepEvents* step = (const HaylenPhysics3DWorlds3DStepEvents*)arguments;
    HaylenPhysics3DBodies3DBodyOfNode bumper;
    HaylenPhysics3DBodies3DPushOptions options;
    HaylenPhysics3DBodies3DMass mass;
    HaylenResult result = bumperFindBody(state, &bumper, error);
    for (size_t index = 0; result == HAYLEN_RESULT_OK && index < step->eventsCount; ++index) {
        const HaylenPhysics3DWorlds3DEvent* event = &step->events[index];
        const bool isFirst = event->first == bumper.body;
        const HaylenHandle thrown = isFirst ? event->second : event->first;
        HaylenVec3 impulse = event->normal;
        float strength = 0.0F;
        if (event->kind != HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_CONTACT_BEGIN || (!isFirst && event->second != bumper.body) || event->pointsCount == 0) {
            continue;
        }

        ++state->bumps;
        result = bodies->getMass(state->bodies.self, step->world, thrown, &mass, error);
        if (result != HAYLEN_RESULT_OK) {
            return result;
        }

        // The normal points from the first body toward the second.
        strength = mass.mass * (float)TEST_BUMPER_SPEED * (isFirst ? 1.0F : -1.0F);
        impulse.x *= strength;
        impulse.y *= strength;
        impulse.z *= strength;
        memset(&options, 0, sizeof options);
        options.header.type = HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE;
        result = bodies->applyImpulse(state->bodies.self, step->world, thrown, impulse, &options, error);
    }

    return result;
}

static HaylenResult bumperArm(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    BumperState* state = (BumperState*)self;
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    const HaylenCallback heard = {bumperHear, state, NULL};
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->tree = tree;
    state->node = node;
    return worlds->listen(state->worlds.self, world, heard, state->owner, error);
}

static HaylenResult bumperLook(void* self, uint64_t* node, HaylenError* error) {
    BumperState* state = (BumperState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    const HaylenPhysics3DBodies3DTable* bodies = (const HaylenPhysics3DBodies3DTable*)state->bodies.table;
    HaylenPhysics3DBodies3DBodyOfNode bumper;
    HaylenPhysics3DBodies3DNodeOfBody seen;
    HaylenPhysics3DBodyTransform3D transform;
    HaylenPhysics3DSimulation3DQueryFilter filter;
    HaylenHandle found = 0;
    float rays[BUMPER_RAYS][BUMPER_RAY_FLOATS];
    HaylenBytes bytes = {rays, sizeof rays};
    HaylenResult result = bumperFindBody(state, &bumper, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = bodies->getTransform(state->bodies.self, bumper.world, bumper.body, &transform, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // The second ray looks far beside the bumper, where nothing stands.
    for (int index = 0; index < BUMPER_RAYS; ++index) {
        rays[index][0] = transform.position.x + (float)index * 50.0F;
        rays[index][1] = transform.position.y;
        rays[index][2] = transform.position.z;
        rays[index][3] = 0.0F;
        rays[index][4] = 1.0F;
        rays[index][5] = 0.0F;
        rays[index][6] = 100.0F;
    }

    memset(&filter, 0, sizeof filter);
    filter.header.type = HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE;
    filter.mask = UINT32_MAX;
    filter.ignored = &bumper.body;
    filter.ignoredCount = 1;
    result = views->write(state->dataViews.self, state->rays, 0, bytes, error);
    if (result == HAYLEN_RESULT_OK) {
        result = worlds->raycastBatch(state->worlds.self, bumper.world, state->rays, &filter, state->hits, state->found, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, state->found, &bytes, error);
    }
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *node = 0;
    memcpy(&found, bytes.data, sizeof found);
    if (found == 0) {
        return HAYLEN_RESULT_OK;
    }

    result = bodies->findNode(state->bodies.self, bumper.world, found, &seen, error);
    *node = result == HAYLEN_RESULT_OK ? seen.node : 0;
    return result;
}

static uint32_t bumperGetBumps(void* self) {
    const BumperState* state = (const BumperState*)self;
    return state->bumps;
}

static HaylenResult bumperStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    BumperState* state = (BumperState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, BUMPER_RAYS * BUMPER_RAY_FLOATS * sizeof(float), &state->rays, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, BUMPER_RAYS * BUMPER_HIT_FLOATS * sizeof(float), &state->hits, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, BUMPER_RAYS * sizeof(HaylenHandle), &state->found, error);
    }

    return result;
}

static void bumperLetGo(const BumperState* state, varn_dataview* view) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    if (view != NULL) {
        (void)views->release(state->dataViews.self, view, NULL);
    }
}

static void bumperStop(void* self) {
    BumperState* state = (BumperState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
    bumperLetGo(state, state->rays);
    bumperLetGo(state, state->hits);
    bumperLetGo(state, state->found);
}

static void bumperRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_bumpers(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestBumpersTable table = {bumperArm, bumperLook, bumperGetBumps};
    BumperState* state = (BumperState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = bumperText(TEST_BUMPERS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = bumperText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = bumperText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[1].resolved = &state->dataViews;
    state->requirements[2].service = bumperText(HAYLEN_PHYSICS3D_WORLDS3D_SERVICE);
    state->requirements[2].resolved = &state->worlds;
    state->requirements[3].service = bumperText(HAYLEN_PHYSICS3D_BODIES3D_SERVICE);
    state->requirements[3].resolved = &state->bodies;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = bumperText("c-bumpers");
    definition->name = bumperText("Bumpers of C");
    definition->version = bumperText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = BUMPER_REQUIREMENTS;
    definition->self = state;
    definition->start = bumperStart;
    definition->stop = bumperStop;
    definition->release = bumperRelease;
    return HAYLEN_RESULT_OK;
}
