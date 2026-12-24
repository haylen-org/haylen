#include "PortalPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenXr.h"

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, its hook of the frame, the owner of its session and what it knows.
typedef struct PortalState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[2];
    HaylenStageHook stages[1];
    HaylenObject lifetimes;
    HaylenObject sessions;
    HaylenOwner owner;
    TestPortalState known;
} PortalState;

static HaylenString portalText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The text of an answer goes with its callback, so the plugin keeps a copy of what fits.
static void portalKeep(PortalState* state, HaylenString sentence) {
    const size_t size = sentence.size < TEST_PORTAL_SENTENCE - 1 ? sentence.size : TEST_PORTAL_SENTENCE - 1;
    if (size > 0) {
        memcpy(state->known.sentence, sentence.data, size);
    }

    state->known.sentence[size] = '\0';
}

static HaylenResult portalHearSupport(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PortalState* state = (PortalState*)user;
    const HaylenXrRuntimeSupport* support = (const HaylenXrRuntimeSupport*)arguments;
    (void)error;
    state->known.support = support->state;
    portalKeep(state, support->reason);
    return HAYLEN_RESULT_OK;
}

static HaylenResult portalHearSession(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PortalState* state = (PortalState*)user;
    const HaylenXrSessionsOpened* opened = (const HaylenXrSessionsOpened*)arguments;
    (void)error;
    state->known.outcome = opened->outcome;
    state->known.session = opened->session;
    portalKeep(state, opened->message);
    return HAYLEN_RESULT_OK;
}

static HaylenResult portalAsk(void* self, HaylenError* error) {
    PortalState* state = (PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenCallback answered = {portalHearSupport, state, NULL};
    return sessions->getSupport(state->sessions.self, HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_VR, state->owner, answered, error);
}

static HaylenResult portalEnter(void* self, HaylenError* error) {
    PortalState* state = (PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenCallback opened = {portalHearSession, state, NULL};
    const HaylenString hands = portalText("handTracking");
    HaylenXrSessionsOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_XR_SESSIONS_OPTIONS_TYPE;
    options.mode = HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_VR;
    options.hasSpace = true;
    options.space = HAYLEN_XR_SESSION_SPACE_LOCAL_FLOOR;
    options.optional = &hands;
    options.optionalCount = 1;
    return sessions->open(state->sessions.self, &options, state->owner, opened, error);
}

static HaylenResult portalLeave(void* self, HaylenError* error) {
    const PortalState* state = (const PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    return sessions->close(state->sessions.self, state->known.session, error);
}

static const TestPortalState* portalGetState(void* self) {
    const PortalState* state = (const PortalState*)self;
    return &state->known;
}

// Reads the head in the frame that the app updates, and lets go of a session that the person ended from the headset.
static HaylenResult portalUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    PortalState* state = (PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    HaylenXrSessionFrame frame;
    HaylenXrSessionLocation head;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)context;
    if (state->known.session == 0) {
        return HAYLEN_RESULT_OK;
    }

    memset(&frame, 0, sizeof frame);
    memset(&head, 0, sizeof head);
    frame.header.type = HAYLEN_XR_SESSION_FRAME_TYPE;
    head.header.type = HAYLEN_XR_SESSION_LOCATION_TYPE;
    result = sessions->getFrame(state->sessions.self, state->known.session, &frame, error);
    if (result == HAYLEN_RESULT_STALE) {
        state->known.session = 0;
        state->known.views = 0;
        return HAYLEN_RESULT_OK;
    }

    state->known.views = frame.viewCount;
    if (result != HAYLEN_RESULT_OK || frame.viewCount == 0) {
        return result;
    }

    result = sessions->locate(state->sessions.self, state->known.session, HAYLEN_XR_SESSION_SPACE_VIEWER, &head, error);
    if (result == HAYLEN_RESULT_OK) {
        state->known.head = head.pose.position;
    }

    return result;
}

static HaylenResult portalStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    PortalState* state = (PortalState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

// The end of the owner ends a session that is still open and gives up a request without its answer.
static void portalStop(void* self) {
    const PortalState* state = (const PortalState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void portalRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `portalRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_portal(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPortalTable table = {portalAsk, portalEnter, portalLeave, portalGetState};
    PortalState* state = (PortalState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = portalText(TEST_PORTAL_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = portalText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = portalText(HAYLEN_XR_SESSIONS_SERVICE);
    state->requirements[1].resolved = &state->sessions;

    state->stages[0].stage = portalText(HAYLEN_STAGE_UPDATE);
    state->stages[0].run = portalUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = portalText("c-portal");
    definition->name = portalText("Portal of C");
    definition->version = portalText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = portalStart;
    definition->stop = portalStop;
    definition->release = portalRelease;
    return HAYLEN_RESULT_OK;
}
