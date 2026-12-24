#include "PatrolPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires, and the areas that a mesh may have.
enum { PATROLS_REQUIREMENTS = 6, PATROLS_AREAS = 64 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of its listeners, the floor that it baked, the cost of every area and the arrivals that it heard.
typedef struct PatrolsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PATROLS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject meshes2d;
    HaylenObject meshes3d;
    HaylenObject agents3d;
    HaylenObject backends3d;
    HaylenObject trees;
    HaylenOwner owner;
    HaylenObject floor;
    float costs[PATROLS_AREAS];
    uint32_t arrivals;
    HaylenVec3 arrival;
} PatrolsState;

static HaylenString patrolsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The way counts for its length alone, so its points go nowhere.
static void patrolsDropPoint(void* user, const void* point) {
    (void)user;
    (void)point;
}

static HaylenResult patrolsJoinCrowd2D(HaylenObject crowd, HaylenVec2 start, HaylenVec2 goal, HaylenError* error) {
    const HaylenNavigation2DCrowd2DTable* table = (const HaylenNavigation2DCrowd2DTable*)crowd.table;
    HaylenNavigation2DCrowd2DAgent agent;
    uint32_t added = 0;
    bool sent = false;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&agent, 0, sizeof agent);
    agent.header.type = HAYLEN_NAVIGATION2D_CROWD2D_AGENT_TYPE;
    agent.position = start;
    agent.radius = 8.0F;
    agent.maxSpeed = 100.0F;
    agent.maxAcceleration = 1000.0F;
    agent.climbSpeed = 50.0F;
    result = table->addAgent(crowd.self, &agent, &added, error);
    return result == HAYLEN_RESULT_OK ? table->setTarget(crowd.self, added, goal, &sent, error) : result;
}

static HaylenResult patrolsJoin2D(void* self, HaylenInstance mesh, HaylenInstance crowd, HaylenVec2 start, HaylenVec2 goal, float* length, HaylenError* error) {
    const PatrolsState* state = (const PatrolsState*)self;
    const HaylenNavigation2DNavMeshes2DTable* meshes = (const HaylenNavigation2DNavMeshes2DTable*)state->meshes2d.table;
    HaylenObject walked;
    HaylenObject crossed;
    HaylenNavigation2DNavMesh2DQuery query;
    HaylenNavigation2DNavMesh2DPathFacts path;
    const HaylenSink points = {patrolsDropPoint, NULL};
    HaylenResult result = meshes->fromInstance(state->meshes2d.self, mesh, &walked, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&query, 0, sizeof query);
    query.header.type = HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE;
    query.filter.header.type = HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE;
    query.filter.costs = state->costs;
    query.filter.costsCount = PATROLS_AREAS;
    query.searchExtents.x = 20.0F;
    query.searchExtents.y = 20.0F;
    query.radius = 8.0F;
    query.maxNodes = 1024;
    query.maxPolygons = 256;
    query.maxPoints = 64;
    result = ((const HaylenNavigation2DNavMesh2DTable*)walked.table)->findPath(walked.self, start, goal, &query, points, &path, error);
    ((const HaylenNavigation2DNavMesh2DTable*)walked.table)->release(walked.self);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *length = path.length;
    result = meshes->crowdFromInstance(state->meshes2d.self, crowd, &crossed, error);
    if (result == HAYLEN_RESULT_OK) {
        result = patrolsJoinCrowd2D(crossed, start, goal, error);
        ((const HaylenNavigation2DCrowd2DTable*)crossed.table)->release(crossed.self);
    }

    return result;
}

static HaylenResult patrolsMeasure3D(const PatrolsState* state, uint64_t tree, HaylenVec3 start, HaylenVec3 goal, float* length, HaylenError* error) {
    const HaylenNavigation3DNavMeshes3DTable* meshes = (const HaylenNavigation3DNavMeshes3DTable*)state->meshes3d.table;
    HaylenObject mesh;
    HaylenNavigation3DNavMesh3DQuery query;
    HaylenNavigation3DNavMesh3DPathFacts path;
    const HaylenSink points = {patrolsDropPoint, NULL};
    HaylenResult result = meshes->find(state->meshes3d.self, tree, patrolsText(""), &mesh, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&query, 0, sizeof query);
    query.header.type = HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE;
    query.filter.header.type = HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE;
    query.filter.costs = state->costs;
    query.filter.costsCount = PATROLS_AREAS;
    query.searchExtents.x = 2.0F;
    query.searchExtents.y = 2.0F;
    query.searchExtents.z = 2.0F;
    query.maxNodes = 1024;
    query.maxPolygons = 256;
    query.maxPoints = 64;
    result = ((const HaylenNavigation3DNavMesh3DTable*)mesh.table)->findPath(mesh.self, start, goal, &query, points, &path, error);
    ((const HaylenNavigation3DNavMesh3DTable*)mesh.table)->release(mesh.self);
    if (result == HAYLEN_RESULT_OK) {
        *length = path.length;
    }

    return result;
}

static HaylenResult patrolsAccompany3D(const PatrolsState* state, uint64_t tree, HaylenVec3 start, HaylenVec3 goal, HaylenError* error) {
    const HaylenNavigation3DNavMeshes3DTable* meshes = (const HaylenNavigation3DNavMeshes3DTable*)state->meshes3d.table;
    const HaylenNavigation3DCrowd3DTable* table = NULL;
    HaylenObject crowd;
    HaylenNavigation3DCrowd3DAgent agent;
    uint32_t added = 0;
    bool sent = false;
    HaylenResult result = meshes->findCrowd(state->meshes3d.self, tree, patrolsText(""), &crowd, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&agent, 0, sizeof agent);
    agent.header.type = HAYLEN_NAVIGATION3D_CROWD3D_AGENT_TYPE;
    agent.position = start;
    agent.position.z += 3.0F;
    agent.radius = 0.4F;
    agent.height = 1.8F;
    agent.maxSpeed = 4.0F;
    agent.maxAcceleration = 20.0F;
    agent.jumpHeight = 1.0F;
    agent.climbSpeed = 1.0F;
    table = (const HaylenNavigation3DCrowd3DTable*)crowd.table;
    result = table->addAgent(crowd.self, &agent, &added, error);
    if (result == HAYLEN_RESULT_OK) {
        goal.z += 3.0F;
        result = table->setTarget(crowd.self, added, goal, &sent, error);
    }

    table->release(crowd.self);
    return result;
}

static const HaylenVariant* patrolsField(const HaylenVariant* fields, const char* name, uint32_t kind) {
    for (size_t index = 0; fields->kind == HAYLEN_VARIANT_MAP && index < fields->value.map.count; ++index) {
        const HaylenString key = fields->value.map.keys[index];
        if (key.size == strlen(name) && memcmp(key.data, name, key.size) == 0 && fields->value.map.values[index].kind == kind) {
            return &fields->value.map.values[index];
        }
    }

    return NULL;
}

static HaylenResult patrolsHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PatrolsState* state = (PatrolsState*)user;
    const HaylenNodesTreesTold* told = (const HaylenNodesTreesTold*)arguments;
    const HaylenVariant* position = patrolsField(&told->value, "position", HAYLEN_VARIANT_VEC3);
    const HaylenVariant* partial = patrolsField(&told->value, "partial", HAYLEN_VARIANT_BOOL);
    (void)error;
    if (position != NULL && partial != NULL && !partial->value.boolean) {
        ++state->arrivals;
        state->arrival = position->value.vec3;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult patrolsSend3D(void* self, uint64_t tree, uint64_t node, HaylenVec3 start, HaylenVec3 goal, float* length, HaylenError* error) {
    PatrolsState* state = (PatrolsState*)self;
    const HaylenNavigation3DAgents3DTable* agents = (const HaylenNavigation3DAgents3DTable*)state->agents3d.table;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const HaylenCallback hear = {patrolsHear, state, NULL};
    bool sent = false;
    HaylenResult result = agents->walkTo(state->agents3d.self, tree, node, goal, &sent, error);
    if (result == HAYLEN_RESULT_OK) {
        result = trees->listenComponent(state->trees.self, tree, node, patrolsText("agent3d"), patrolsText("arrive"), hear, state->owner, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = patrolsMeasure3D(state, tree, start, goal, length, error);
    }

    return result == HAYLEN_RESULT_OK ? patrolsAccompany3D(state, tree, start, goal, error) : result;
}

// Bakes a floor around the origin with the backend of the engine and keeps its mesh.
static HaylenResult patrolsBake3D(PatrolsState* state, HaylenError* error) {
    static const float vertices[] = {-20.0F, 0.0F, -10.0F, -20.0F, 0.0F, 10.0F, 20.0F, 0.0F, 10.0F, 20.0F, 0.0F, -10.0F};
    static const uint32_t triangles[] = {0, 1, 2, 0, 2, 3};
    static const uint32_t triangleAreas[] = {1, 1};
    const HaylenNavigation3DBackends3DTable* backends = (const HaylenNavigation3DBackends3DTable*)state->backends3d.table;
    const HaylenString ground = patrolsText("ground");
    HaylenObject recast;
    HaylenNavigation3DNavGeometry3D geometry;
    HaylenNavigation3DBakeSettings3D settings;
    HaylenResult result = backends->find(state->backends3d.self, patrolsText("recast"), &recast, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&geometry, 0, sizeof geometry);
    geometry.header.type = HAYLEN_NAVIGATION3D_NAV_GEOMETRY3D_TYPE;
    geometry.areas = &ground;
    geometry.areasCount = 1;
    geometry.vertices = vertices;
    geometry.verticesCount = sizeof vertices / sizeof vertices[0];
    geometry.triangles = triangles;
    geometry.trianglesCount = sizeof triangles / sizeof triangles[0];
    geometry.triangleAreas = triangleAreas;
    geometry.triangleAreasCount = sizeof triangleAreas / sizeof triangleAreas[0];

    memset(&settings, 0, sizeof settings);
    settings.header.type = HAYLEN_NAVIGATION3D_BAKE_SETTINGS3D_TYPE;
    settings.cellSize = 0.3F;
    settings.cellHeight = 0.2F;
    settings.agentHeight = 2.0F;
    settings.agentRadius = 0.6F;
    settings.agentMaxClimb = 0.9F;
    settings.agentMaxSlope = 0.785F;
    settings.regionMinArea = 6.0F;
    settings.regionMergeArea = 36.0F;
    settings.edgeMaxLength = 12.0F;
    settings.edgeMaxError = 0.4F;
    settings.polygonMaxVertices = 6;
    settings.detailSampleDistance = 1.8F;
    settings.detailSampleMaxError = 0.2F;
    settings.partition = HAYLEN_NAVIGATION3D_PARTITION3D_WATERSHED;
    settings.tileSize = 32.0F;
    return ((const HaylenNavigation3DBackend3DTable*)recast.table)->bake(recast.self, &geometry, &settings, &state->floor, error);
}

// The world shares the mesh, so the plugin holds the object that it answers until `patrolsClear3D`.
static HaylenResult patrolsRaise3D(void* self, uint64_t tree, HaylenInstance* mesh, HaylenError* error) {
    PatrolsState* state = (PatrolsState*)self;
    const HaylenNavigation3DNavMeshes3DTable* meshes = (const HaylenNavigation3DNavMeshes3DTable*)state->meshes3d.table;
    const HaylenDVec3 origin = {0.0, 0.0, 0.0};
    HaylenNavigation3DCrowd3DOptions crowd;
    HaylenResult result = patrolsBake3D(state, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&crowd, 0, sizeof crowd);
    crowd.header.type = HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE;
    crowd.maxAgents = 16;
    crowd.maxAgentRadius = 0.6F;
    crowd.pathBudget = 100;
    result = meshes->setMesh(state->meshes3d.self, tree, patrolsText(""), state->floor, &crowd, origin, error);
    return result == HAYLEN_RESULT_OK ? meshes->getInstance(state->meshes3d.self, state->floor, mesh, error) : result;
}

static HaylenResult patrolsClear3D(void* self, uint64_t tree, HaylenError* error) {
    PatrolsState* state = (PatrolsState*)self;
    const HaylenNavigation3DNavMeshes3DTable* meshes = (const HaylenNavigation3DNavMeshes3DTable*)state->meshes3d.table;
    const HaylenObject none = {NULL, NULL};
    const HaylenDVec3 origin = {0.0, 0.0, 0.0};
    HaylenNavigation3DCrowd3DOptions crowd;
    ((const HaylenNavigation3DNavMesh3DTable*)state->floor.table)->release(state->floor.self);
    state->floor = none;
    memset(&crowd, 0, sizeof crowd);
    crowd.header.type = HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE;
    return meshes->setMesh(state->meshes3d.self, tree, patrolsText(""), none, &crowd, origin, error);
}

static uint32_t patrolsGetArrival(void* self, HaylenVec3* position) {
    const PatrolsState* state = (const PatrolsState*)self;
    *position = state->arrival;
    return state->arrivals;
}

static HaylenResult patrolsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    PatrolsState* state = (PatrolsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;
    for (int area = 0; area < PATROLS_AREAS; ++area) {
        state->costs[area] = 1.0F;
    }

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void patrolsStop(void* self) {
    const PatrolsState* state = (const PatrolsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void patrolsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `patrolsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_patrols(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPatrolsTable table = {patrolsJoin2D, patrolsSend3D, patrolsRaise3D, patrolsClear3D, patrolsGetArrival};
    PatrolsState* state = (PatrolsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = patrolsText(TEST_PATROLS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = patrolsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = patrolsText(HAYLEN_NAVIGATION2D_NAV_MESHES2D_SERVICE);
    state->requirements[1].resolved = &state->meshes2d;
    state->requirements[2].service = patrolsText(HAYLEN_NAVIGATION3D_NAV_MESHES3D_SERVICE);
    state->requirements[2].resolved = &state->meshes3d;
    state->requirements[3].service = patrolsText(HAYLEN_NAVIGATION3D_AGENTS3D_SERVICE);
    state->requirements[3].resolved = &state->agents3d;
    state->requirements[4].service = patrolsText(HAYLEN_NAVIGATION3D_BACKENDS3D_SERVICE);
    state->requirements[4].resolved = &state->backends3d;
    state->requirements[5].service = patrolsText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[5].resolved = &state->trees;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = patrolsText("c-patrols");
    definition->name = patrolsText("Patrols of C");
    definition->version = patrolsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = PATROLS_REQUIREMENTS;
    definition->self = state;
    definition->start = patrolsStart;
    definition->stop = patrolsStop;
    definition->release = patrolsRelease;
    return HAYLEN_RESULT_OK;
}
