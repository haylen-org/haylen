#include "PortalPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenXr.h"

// The joints of both hands with nine floats each, the place of the tip of the index finger of the right hand among them, and the room for the triangles of a mesh.
enum { PORTAL_REQUIREMENTS = 3, PORTAL_JOINTS = 52, PORTAL_JOINT_FLOATS = 9, PORTAL_FINGERTIP = 36, PORTAL_VERTICES = 64, PORTAL_INDICES = 192 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, its hook of the frame, the owner of its session and what it knows.
typedef struct PortalState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PORTAL_REQUIREMENTS];
    HaylenStageHook stages[1];
    HaylenObject lifetimes;
    HaylenObject sessions;
    HaylenObject views;
    varn_dataview* joints;
    varn_dataview* vertices;
    varn_dataview* indices;
    uint64_t mesh;
    uint64_t revision;
    HaylenOwner owner;
    TestPortalState known;
} PortalState;

static HaylenString portalText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The text of an answer goes with its call, so the plugin keeps a copy of what fits.
static void portalCopy(HaylenString text, char* target, size_t room) {
    const size_t size = text.size < room - 1 ? text.size : room - 1;
    if (size > 0) {
        memcpy(target, text.data, size);
    }

    target[size] = '\0';
}

static void portalKeep(PortalState* state, HaylenString sentence) {
    portalCopy(sentence, state->known.sentence, TEST_PORTAL_SENTENCE);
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

// Reads the joints of both hands in one call into the memory of the plugin.
static HaylenResult portalSeeHands(PortalState* state, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->views.table;
    TestPortalSight* sight = &state->known.sight;
    float joints[PORTAL_JOINTS][PORTAL_JOINT_FLOATS];
    HaylenXrSessionsHands hands;
    HaylenBytes bytes;
    size_t joint = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&hands, 0, sizeof hands);
    hands.header.type = HAYLEN_XR_SESSIONS_HANDS_TYPE;
    result = sessions->readHands(state->sessions.self, state->known.session, state->joints, &hands, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = views->read(state->views.self, state->joints, &bytes, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memcpy(joints, bytes.data, sizeof joints);
    sight->leftTracked = hands.left.tracked;
    sight->rightTracked = hands.right.tracked;
    sight->pinch = hands.right.pinch;
    sight->trackedJoints = 0;
    for (joint = 0; joint < PORTAL_JOINTS; ++joint) {
        sight->trackedJoints += joints[joint][0] > 0.5F ? 1U : 0U;
    }

    sight->fingertip.x = joints[PORTAL_FINGERTIP][1];
    sight->fingertip.y = joints[PORTAL_FINGERTIP][2];
    sight->fingertip.z = joints[PORTAL_FINGERTIP][3];
    return HAYLEN_RESULT_OK;
}

static void portalSeePlane(void* user, const void* item) {
    TestPortalSight* sight = &((PortalState*)user)->known.sight;
    const HaylenXrSessionsPlane* plane = (const HaylenXrSessionsPlane*)item;
    sight->floorPoints = plane->polygonCount;
    portalCopy(plane->plane.label, sight->floorLabel, TEST_PORTAL_NAME);
}

// Remembers the mesh, whose triangles the plugin reads once the listing ended and only for a new revision.
static void portalSeeMesh(void* user, const void* item) {
    PortalState* state = (PortalState*)user;
    const HaylenXrSessionsSceneMesh* mesh = (const HaylenXrSessionsSceneMesh*)item;
    if (mesh->mesh.id != state->mesh || mesh->revision != state->revision) {
        state->mesh = mesh->mesh.id;
        state->revision = mesh->revision;
        state->known.sight.triangles = 0;
    }
}

static void portalSeeAnchor(void* user, const void* item) {
    const HaylenXrSessionsAnchor* anchor = (const HaylenXrSessionsAnchor*)item;
    portalCopy(anchor->anchor.persistentId, ((PortalState*)user)->known.sight.anchor, TEST_PORTAL_NAME);
}

static HaylenResult portalReadMesh(PortalState* state, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->views.table;
    TestPortalSight* sight = &state->known.sight;
    HaylenBytes vertices;
    HaylenBytes indices;
    uint32_t corners[3];
    HaylenResult result = sessions->readSceneMesh(state->sessions.self, state->known.session, state->mesh, state->vertices, state->indices, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = views->read(state->views.self, state->vertices, &vertices, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = views->read(state->views.self, state->indices, &indices, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memcpy(corners, indices.data, sizeof corners);
    memcpy(&sight->corner, (const unsigned char*)vertices.data + corners[2] * sizeof sight->corner, sizeof sight->corner);
    sight->triangles = 1;
    ++sight->meshReads;
    return HAYLEN_RESULT_OK;
}

// Looks at the hands, the planes, the meshes and the anchors of the room.
static HaylenResult portalLook(void* self, HaylenError* error) {
    PortalState* state = (PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenSink planes = {portalSeePlane, state};
    const HaylenSink meshes = {portalSeeMesh, state};
    const HaylenSink anchors = {portalSeeAnchor, state};
    HaylenResult result = portalSeeHands(state, error);
    if (result == HAYLEN_RESULT_OK) {
        result = sessions->listPlanes(state->sessions.self, state->known.session, planes, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = sessions->listAnchors(state->sessions.self, state->known.session, anchors, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = sessions->listSceneMeshes(state->sessions.self, state->known.session, meshes, error);
    }

    return result == HAYLEN_RESULT_OK && state->mesh != 0 && state->known.sight.triangles == 0 ? portalReadMesh(state, error) : result;
}

static HaylenResult portalSeeFace(void* self, HaylenError* error) {
    const PortalState* state = (const PortalState*)self;
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    HaylenXrSessionsFace face;
    memset(&face, 0, sizeof face);
    face.header.type = HAYLEN_XR_SESSIONS_FACE_TYPE;
    return sessions->readFace(state->sessions.self, state->known.session, NULL, &face, error);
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
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->views.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->views.self, PORTAL_JOINTS * PORTAL_JOINT_FLOATS * sizeof(float), &state->joints, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->views.self, PORTAL_VERTICES * sizeof(HaylenVec3), &state->vertices, error);
    }

    return result == HAYLEN_RESULT_OK ? views->allocate(state->views.self, PORTAL_INDICES * sizeof(uint32_t), &state->indices, error) : result;
}

// The end of the owner ends a session that is still open and gives up a request without its answer.
static void portalStop(void* self) {
    const PortalState* state = (const PortalState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->views.table;
    lifetimes->end(state->lifetimes.self, state->owner);
    views->release(state->views.self, state->joints, NULL);
    views->release(state->views.self, state->vertices, NULL);
    views->release(state->views.self, state->indices, NULL);
}

static void portalRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `portalRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_portal(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPortalTable table = {portalAsk, portalEnter, portalLeave, portalLook, portalSeeFace, portalGetState};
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
    state->requirements[2].service = portalText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[2].resolved = &state->views;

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
    definition->requirementCount = PORTAL_REQUIREMENTS;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = portalStart;
    definition->stop = portalStop;
    definition->release = portalRelease;
    return HAYLEN_RESULT_OK;
}
