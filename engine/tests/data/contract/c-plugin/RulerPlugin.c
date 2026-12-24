#include "RulerPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenXr.h"

enum { RULER_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, the owner of what it makes, the session of the app, its hit test, the texture of the camera, the nearest place that the ray met and what it measured.
typedef struct RulerState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[RULER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject sessions;
    HaylenObject textures;
    HaylenOwner owner;
    HaylenHandle session;
    HaylenHandle ray;
    HaylenHandle camera;
    HaylenXrSessionPose nearest;
    TestRulerReading reading;
} RulerState;

static HaylenString rulerText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static void rulerSeeSession(void* user, const void* item) {
    const HaylenXrSessionsInfo* info = (const HaylenXrSessionsInfo*)item;
    if (info->mode == HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR) {
        ((RulerState*)user)->session = info->session;
    }
}

// Casts a ray from the head of the person through the middle of the view, which meets planes alone, and takes the texture of the camera.
static HaylenResult rulerAim(void* self, HaylenError* error) {
    RulerState* state = (RulerState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenSink seen = {rulerSeeSession, state};
    HaylenXrSessionHitTest ray;
    HaylenResult result = HAYLEN_RESULT_OK;
    sessions->list(state->sessions.self, seen);
    memset(&ray, 0, sizeof ray);
    ray.header.type = HAYLEN_XR_SESSION_HIT_TEST_TYPE;
    ray.space = HAYLEN_XR_SESSION_SPACE_VIEWER;
    ray.direction.z = -1.0F;
    ray.kinds = 1U << HAYLEN_XR_SESSION_HIT_KIND_PLANE;
    result = sessions->addHitTest(state->sessions.self, state->session, &ray, state->owner, &state->ray, error);
    return result == HAYLEN_RESULT_OK ? sessions->getCameraTexture(state->sessions.self, state->session, 0, state->owner, &state->camera, error) : result;
}

static void rulerSeeHit(void* user, const void* item) {
    RulerState* state = (RulerState*)user;
    const HaylenXrTrackingHit* hit = (const HaylenXrTrackingHit*)item;
    if (state->reading.hits == 0) {
        state->nearest = hit->pose;
        state->reading.distance = hit->distance;
        state->reading.plane = hit->plane;
    }

    ++state->reading.hits;
}

static void rulerSeeCamera(void* user, const void* item) {
    ((RulerState*)user)->reading.cameraWidth = ((const HaylenXrSessionsCamera*)item)->width;
}

// Reads the light, the depth in the middle of the view and the camera behind it.
static HaylenResult rulerReadRoom(RulerState* state, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)state->textures.table;
    const HaylenSink cameras = {rulerSeeCamera, state};
    const HaylenVec2 middle = {0.25F, 0.75F};
    HaylenXrSessionsLight light;
    HaylenGraphicsTexturesDescription image;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&light, 0, sizeof light);
    memset(&image, 0, sizeof image);
    light.header.type = HAYLEN_XR_SESSIONS_LIGHT_TYPE;
    image.header.type = HAYLEN_GRAPHICS_TEXTURES_DESCRIPTION_TYPE;
    result = sessions->getLight(state->sessions.self, state->session, &light, error);
    if (result == HAYLEN_RESULT_OK) {
        state->reading.lux = light.light.mainIntensity;
        state->reading.harmonics = light.harmonicsCount;
        result = sessions->getDistance(state->sessions.self, state->session, 0, middle, &state->reading.depth, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = sessions->listCameras(state->sessions.self, state->session, cameras, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = textures->describe(state->textures.self, state->camera, &image, error);
        state->reading.textureWidth = image.width;
    }

    return result;
}

// Anchors the first place that the ray met, so the measure stays on the floor while the phone moves.
static HaylenResult rulerMeasure(void* self, HaylenError* error) {
    RulerState* state = (RulerState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenSink hits = {rulerSeeHit, state};
    HaylenResult result = HAYLEN_RESULT_OK;
    state->reading.hits = 0;
    result = sessions->readHits(state->sessions.self, state->ray, hits, error);
    if (result == HAYLEN_RESULT_OK && state->reading.hits > 0 && state->reading.anchor == 0) {
        result = sessions->addAnchor(state->sessions.self, state->session, &state->nearest, state->owner, &state->reading.anchor, error);
    }

    return result == HAYLEN_RESULT_OK ? rulerReadRoom(state, error) : result;
}

static HaylenResult rulerPutAway(void* self, HaylenError* error) {
    RulerState* state = (RulerState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenResult result = sessions->removeHitTest(state->sessions.self, state->ray, error);
    return result == HAYLEN_RESULT_OK ? sessions->removeAnchor(state->sessions.self, state->session, state->reading.anchor, error) : result;
}

static const TestRulerReading* rulerGetReading(void* self) {
    const RulerState* state = (const RulerState*)self;
    return &state->reading;
}

static HaylenResult rulerStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    RulerState* state = (RulerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void rulerStop(void* self) {
    const RulerState* state = (const RulerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void rulerRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `rulerRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_ruler(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestRulerTable table = {rulerAim, rulerMeasure, rulerPutAway, rulerGetReading};
    RulerState* state = (RulerState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = rulerText(TEST_RULER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = rulerText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = rulerText(HAYLEN_XR_SESSIONS_SERVICE);
    state->requirements[1].resolved = &state->sessions;
    state->requirements[2].service = rulerText(HAYLEN_GRAPHICS_TEXTURES_SERVICE);
    state->requirements[2].resolved = &state->textures;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = rulerText("c-ruler");
    definition->name = rulerText("Ruler of C");
    definition->version = rulerText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = RULER_REQUIREMENTS;
    definition->self = state;
    definition->start = rulerStart;
    definition->stop = rulerStop;
    definition->release = rulerRelease;
    return HAYLEN_RESULT_OK;
}
