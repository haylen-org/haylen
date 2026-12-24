#include "TrafficPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics3D.h"

// The services that the plugin requires.
enum { TRAFFIC_REQUIREMENTS = 7 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, its hook of the frame, the owner of everything that it makes, the source of picks and the place of the car on the lane.
typedef struct TrafficState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[TRAFFIC_REQUIREMENTS];
    HaylenStageHook stages[1];
    HaylenObject lifetimes;
    HaylenObject meshes;
    HaylenObject materials;
    HaylenObject worlds;
    HaylenObject cameras;
    HaylenObject views;
    HaylenObject picks;
    HaylenOwner owner;
    HaylenHandle mesh;
    HaylenHandle material;
    HaylenHandle world;
    HaylenHandle camera;
    HaylenHandle car;
    HaylenHandle source;
    HaylenVec3 place;
} TrafficState;

static HaylenString trafficText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenMat4 trafficMatrix(float x, float y, float z) {
    const HaylenMat4 matrix = {{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, x, y, z, 1.0F}};
    return matrix;
}

// The lane starts two meters above the origin of the world and runs along x.
static HaylenMat4 trafficGetLane(void) {
    return trafficMatrix(0.0F, 2.0F, 0.0F);
}

// The front of the car, a square of one meter that rays hit.
static HaylenResult trafficMakeMesh(TrafficState* state, HaylenError* error) {
    static const float positions[12] = {-0.5F, -0.5F, 0.0F, 0.5F, -0.5F, 0.0F, 0.5F, 0.5F, 0.0F, -0.5F, 0.5F, 0.0F};
    static const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    const HaylenGraphics3DMeshes3DTable* meshes = (const HaylenGraphics3DMeshes3DTable*)state->meshes.table;
    HaylenGraphics3DMeshes3DAttribute attribute;
    HaylenGraphics3DMeshes3DOptions options;
    memset(&attribute, 0, sizeof attribute);
    attribute.header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attribute.semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_POSITION;
    attribute.values.data = positions;
    attribute.values.size = sizeof positions;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE;
    options.vertexCount = 4;
    options.attributes = &attribute;
    options.attributesCount = 1;
    options.indexType = HAYLEN_GPU_INDEX_TYPE_UINT16;
    options.indices.data = indices;
    options.indices.size = sizeof indices;
    options.generateNormals = true;
    options.pickable = true;
    options.label = trafficText("Car of C");
    return meshes->create(state->meshes.self, state->owner, &options, &state->mesh, error);
}

static HaylenResult trafficMakeMaterial(TrafficState* state, HaylenError* error) {
    const HaylenGraphics3DMaterials3DTable* materials = (const HaylenGraphics3DMaterials3DTable*)state->materials.table;
    HaylenGraphics3DMaterials3DOptions options;
    materials->getDefaults(state->materials.self, &options);
    return materials->create(state->materials.self, state->owner, &options, &state->material, error);
}

static HaylenResult trafficMakeWorld(TrafficState* state, HaylenError* error) {
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DRenderWorlds3DWorldOptions world;
    HaylenGraphics3DRenderWorlds3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&world, 0, sizeof world);
    world.header.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE;
    result = worlds->create(state->worlds.self, state->owner, &world, &state->world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    worlds->getDefaults(state->worlds.self, &options);
    options.materials = &state->material;
    options.materialsCount = 1;
    return worlds->addMesh(state->worlds.self, state->world, state->mesh, trafficGetLane(), &options, state->owner, &state->car, error);
}

// The camera stands four meters in front of the car.
static HaylenResult trafficMakeCamera(TrafficState* state, HaylenError* error) {
    const HaylenGraphics3DCameras3DTable* cameras = (const HaylenGraphics3DCameras3DTable*)state->cameras.table;
    const HaylenVec3 position = {1.0F, 2.0F, 4.0F};
    HaylenGraphics3DCameras3DOptions options;
    const HaylenResult result = cameras->getDefaults(state->cameras.self, &options, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    options.position = position;
    return cameras->create(state->cameras.self, state->owner, &options, &state->camera, error);
}

static HaylenResult sourcePlace(void* self, HaylenHandle instance, HaylenGraphics3DPickSource3DPlacement* result, HaylenError* error) {
    const TrafficState* state = (const TrafficState*)self;
    (void)error;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_GRAPHICS3D_PICK_SOURCE3D_PLACEMENT_TYPE;
    if (instance == state->car) {
        result->placed = true;
        result->movable = true;
        result->transform = trafficMatrix(state->place.x, state->place.y, state->place.z);
        result->parent = trafficGetLane();
    }

    return HAYLEN_RESULT_OK;
}

// A car keeps to its lane, so the gizmo moves it along the lane alone.
static HaylenResult sourceMove(void* self, HaylenHandle instance, HaylenMat4 transform, HaylenError* error) {
    TrafficState* state = (TrafficState*)self;
    (void)instance;
    (void)error;
    state->place.x = transform.values[12];
    return HAYLEN_RESULT_OK;
}

static HaylenResult trafficAddSource(TrafficState* state, HaylenError* error) {
    static const HaylenGraphics3DPickSource3DTable sourceTable = {sourcePlace, sourceMove};
    const HaylenGraphics3DPickSources3DTable* picks = (const HaylenGraphics3DPickSources3DTable*)state->picks.table;
    const HaylenObject source = {&sourceTable, state};
    return picks->add(state->picks.self, trafficText("traffic"), source, state->owner, &state->source, error);
}

// Places the car where the plugin keeps it, whatever moved its instance since the last frame, and draws the lane.
static HaylenResult trafficRender(void* self, const HaylenStageContext* context, HaylenError* error) {
    const TrafficState* state = (const TrafficState*)self;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    const HaylenGraphics3DViews3DTable* views = (const HaylenGraphics3DViews3DTable*)state->views.table;
    HaylenGraphics3DViews3DOptions options;
    const HaylenResult placed = worlds->teleport(state->worlds.self, state->car, trafficMatrix(state->place.x, state->place.y + 2.0F, state->place.z), error);
    (void)context;
    if (placed != HAYLEN_RESULT_OK) {
        return placed;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_VIEWS3D_OPTIONS_TYPE;
    return views->render(state->views.self, state->world, state->camera, &options, error);
}

static HaylenVec3 trafficGetPlace(void* self) {
    const TrafficState* state = (const TrafficState*)self;
    return state->place;
}

static HaylenResult trafficRemoveSource(void* self, HaylenError* error) {
    const TrafficState* state = (const TrafficState*)self;
    const HaylenGraphics3DPickSources3DTable* picks = (const HaylenGraphics3DPickSources3DTable*)state->picks.table;
    return picks->remove(state->picks.self, state->source, error);
}

static HaylenResult trafficStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    typedef HaylenResult (*Step)(TrafficState*, HaylenError*);
    static const Step steps[] = {trafficMakeMesh, trafficMakeMaterial, trafficMakeWorld, trafficMakeCamera, trafficAddSource};
    TrafficState* state = (TrafficState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    state->place.x = 1.0F;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    for (size_t step = 0; step < sizeof steps / sizeof steps[0] && result == HAYLEN_RESULT_OK; ++step) {
        result = steps[step](state, error);
    }

    return result;
}

static void trafficStop(void* self) {
    TrafficState* state = (TrafficState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

// Lets go of what a failed start left, and frees the state.
static void trafficRelease(void* self) {
    trafficStop(self);
    free(self);
}

static void trafficRequire(TrafficState* state, size_t index, const char* service, HaylenObject* resolved) {
    state->requirements[index].service = trafficText(service);
    state->requirements[index].resolved = resolved;
}

// The state of each definition holds everything that the definition points to, which `trafficRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_traffic(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestTrafficTable table = {trafficGetPlace, trafficRemoveSource};
    TrafficState* state = (TrafficState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = trafficText(TEST_TRAFFIC_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->stages[0].stage = trafficText(HAYLEN_STAGE_RENDER);
    state->stages[0].run = trafficRender;

    trafficRequire(state, 0, HAYLEN_CORE_LIFETIMES_SERVICE, &state->lifetimes);
    trafficRequire(state, 1, HAYLEN_GRAPHICS3D_MESHES3D_SERVICE, &state->meshes);
    trafficRequire(state, 2, HAYLEN_GRAPHICS3D_MATERIALS3D_SERVICE, &state->materials);
    trafficRequire(state, 3, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SERVICE, &state->worlds);
    trafficRequire(state, 4, HAYLEN_GRAPHICS3D_CAMERAS3D_SERVICE, &state->cameras);
    trafficRequire(state, 5, HAYLEN_GRAPHICS3D_VIEWS3D_SERVICE, &state->views);
    trafficRequire(state, 6, HAYLEN_GRAPHICS3D_PICK_SOURCES3D_SERVICE, &state->picks);

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = trafficText("c-traffic");
    definition->name = trafficText("Traffic of C");
    definition->version = trafficText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = TRAFFIC_REQUIREMENTS;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = trafficStart;
    definition->stop = trafficStop;
    definition->release = trafficRelease;
    return HAYLEN_RESULT_OK;
}
