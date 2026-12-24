#include "HoverPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The rays that look for the ground, one under the middle of the body and one under each side, and the floats of a ray and of a hit.
enum { HOVER_RAYS = 3, HOVER_RAY_FLOATS = 5, HOVER_HIT_FLOATS = 6 };

enum { HOVER_REQUIREMENTS = 4 };

// What the plugin keeps for one engine, which its definition points to: the views hold the rays of a step, their hits and the bodies that they hit.
typedef struct HoverState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[HOVER_REQUIREMENTS];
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
    HaylenHandle hook;
    HaylenHandle ground;
    uint32_t landings;
} HoverState;

static HaylenString hoverText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult hoverFindBody(const HoverState* state, HaylenPhysics2DBodies2DBodyOfNode* place, HaylenError* error) {
    const HaylenPhysics2DBodies2DTable* bodies = (const HaylenPhysics2DBodies2DTable*)state->bodies.table;
    return bodies->findOfNode(state->bodies.self, state->tree, state->node, place, error);
}

// Casts the rays down from the body in one call and answers the distance of the closest hit, or a negative one without a hit.
static HaylenResult hoverMeasure(HoverState* state, const HaylenPhysics2DBodies2DBodyOfNode* place, HaylenVec2 position, float* distance, HaylenError* error) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    HaylenPhysics2DSimulation2DQueryFilter filter;
    float rays[HOVER_RAYS][HOVER_RAY_FLOATS];
    HaylenBytes bytes = {rays, sizeof rays};
    HaylenResult result = HAYLEN_RESULT_OK;
    for (int index = 0; index < HOVER_RAYS; ++index) {
        rays[index][0] = position.x + (float)(index - 1) * 8.0F;
        rays[index][1] = position.y;
        rays[index][2] = 0.0F;
        rays[index][3] = 1.0F;
        rays[index][4] = 400.0F;
    }

    result = views->write(state->dataViews.self, state->rays, 0, bytes, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&filter, 0, sizeof filter);
    filter.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE;
    filter.mask = UINT32_MAX;
    filter.ignored = &place->body;
    filter.ignoredCount = 1;
    result = worlds->raycastBatch(state->worlds.self, place->world, state->rays, &filter, state->hits, state->found, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *distance = -1.0F;
    result = views->read(state->dataViews.self, state->hits, &bytes, error);
    for (int index = 0; result == HAYLEN_RESULT_OK && index < HOVER_RAYS; ++index) {
        const float* hit = (const float*)bytes.data + index * HOVER_HIT_FLOATS;
        if (hit[0] > 0.0F && (*distance < 0.0F || hit[1] < *distance)) {
            *distance = hit[1];
        }
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = views->read(state->dataViews.self, state->found, &bytes, error);
    if (result == HAYLEN_RESULT_OK) {
        memcpy(&state->ground, bytes.data, sizeof state->ground);
    }

    return result;
}

// Holds the body at its height by a force against the gravity, as a damped spring does.
static HaylenResult hoverRun(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) {
    HoverState* state = (HoverState*)self;
    const HaylenPhysics2DBodies2DTable* bodies = (const HaylenPhysics2DBodies2DTable*)state->bodies.table;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    HaylenPhysics2DBodies2DBodyOfNode place;
    HaylenPhysics2DBodies2DPushOptions options;
    HaylenPhysics2DBodies2DMass mass;
    HaylenPhysics2DSimulation2DBodyTransform transform;
    HaylenVec2 gravity;
    HaylenVec2 velocity;
    HaylenVec2 force = {0.0F, 0.0F};
    float distance = 0.0F;
    HaylenResult result = hoverFindBody(state, &place, error);
    (void)deltaSeconds;
    if (result != HAYLEN_RESULT_OK || place.body == 0) {
        return result;
    }

    result = bodies->getTransform(state->bodies.self, world, place.body, &transform, error);
    if (result == HAYLEN_RESULT_OK) {
        result = hoverMeasure(state, &place, transform.position, &distance, error);
    }
    if (result != HAYLEN_RESULT_OK || distance < 0.0F) {
        return result;
    }

    result = bodies->getMass(state->bodies.self, world, place.body, &mass, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = bodies->getLinearVelocity(state->bodies.self, world, place.body, &velocity, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = worlds->getGravity(state->worlds.self, world, &gravity, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE;
    force.y = -mass.mass * (gravity.y + 100.0F * ((float)TEST_HOVER_HEIGHT - distance) + 20.0F * velocity.y);
    return bodies->applyForce(state->bodies.self, world, place.body, force, &options, error);
}

// Hears every event of a step in one list, and lets the body jump off what it landed on.
static HaylenResult hoverHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    HoverState* state = (HoverState*)user;
    const HaylenPhysics2DBodies2DTable* bodies = (const HaylenPhysics2DBodies2DTable*)state->bodies.table;
    const HaylenPhysics2DWorlds2DStepEvents* step = (const HaylenPhysics2DWorlds2DStepEvents*)arguments;
    HaylenPhysics2DBodies2DBodyOfNode place;
    HaylenPhysics2DBodies2DPushOptions options;
    HaylenPhysics2DBodies2DMass mass;
    HaylenVec2 impulse = {0.0F, 0.0F};
    HaylenResult result = hoverFindBody(state, &place, error);
    for (size_t index = 0; result == HAYLEN_RESULT_OK && index < step->eventsCount; ++index) {
        const HaylenPhysics2DWorlds2DEvent* event = &step->events[index];
        if (event->kind != HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_CONTACT_BEGIN || (event->first != place.body && event->second != place.body) || event->pointsCount == 0) {
            continue;
        }

        ++state->landings;
        result = bodies->getMass(state->bodies.self, step->world, place.body, &mass, error);
        if (result != HAYLEN_RESULT_OK) {
            return result;
        }

        memset(&options, 0, sizeof options);
        options.header.type = HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE;
        impulse.y = -mass.mass * (float)TEST_HOVER_JUMP;
        result = bodies->applyImpulse(state->bodies.self, step->world, place.body, impulse, &options, error);
    }

    return result;
}

static HaylenResult hoverLift(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    static const HaylenPhysics2DStepHook2DTable hookTable = {hoverRun};
    HoverState* state = (HoverState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenObject hook = {&hookTable, state};
    const HaylenCallback heard = {hoverHear, state, NULL};
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->tree = tree;
    state->node = node;
    result = worlds->listen(state->worlds.self, world, heard, state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return worlds->addStepHook(state->worlds.self, world, HAYLEN_PHYSICS2D_WORLDS2D_STEP_PHASE_BEFORE, hook, state->owner, &state->hook, error);
}

static HaylenResult hoverDrop(void* self, HaylenError* error) {
    HoverState* state = (HoverState*)self;
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    return worlds->removeStepHook(state->worlds.self, state->hook, error);
}

static uint32_t hoverGetLandings(void* self) {
    const HoverState* state = (const HoverState*)self;
    return state->landings;
}

static HaylenHandle hoverGetGround(void* self) {
    const HoverState* state = (const HoverState*)self;
    return state->ground;
}

static HaylenResult hoverStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    HoverState* state = (HoverState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, HOVER_RAYS * HOVER_RAY_FLOATS * sizeof(float), &state->rays, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, HOVER_RAYS * HOVER_HIT_FLOATS * sizeof(float), &state->hits, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, HOVER_RAYS * sizeof(HaylenHandle), &state->found, error);
    }

    return result;
}

static void hoverLetGo(const HoverState* state, varn_dataview* view) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    if (view != NULL) {
        (void)views->release(state->dataViews.self, view, NULL);
    }
}

static void hoverStop(void* self) {
    HoverState* state = (HoverState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
    hoverLetGo(state, state->rays);
    hoverLetGo(state, state->hits);
    hoverLetGo(state, state->found);
}

static void hoverRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hover(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestHoverTable table = {hoverLift, hoverDrop, hoverGetLandings, hoverGetGround};
    HoverState* state = (HoverState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = hoverText(TEST_HOVER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = hoverText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = hoverText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[1].resolved = &state->dataViews;
    state->requirements[2].service = hoverText(HAYLEN_PHYSICS2D_WORLDS2D_SERVICE);
    state->requirements[2].resolved = &state->worlds;
    state->requirements[3].service = hoverText(HAYLEN_PHYSICS2D_BODIES2D_SERVICE);
    state->requirements[3].resolved = &state->bodies;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = hoverText("c-hover");
    definition->name = hoverText("Hovering bodies of C");
    definition->version = hoverText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = HOVER_REQUIREMENTS;
    definition->self = state;
    definition->start = hoverStart;
    definition->stop = hoverStop;
    definition->release = hoverRelease;
    return HAYLEN_RESULT_OK;
}
