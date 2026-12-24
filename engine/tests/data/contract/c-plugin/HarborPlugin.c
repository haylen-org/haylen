#include "HarborPlugin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The services that the plugin requires, the vertices along the flag and down its pole, and the most drops of the water.
enum { HARBOR_REQUIREMENTS = 7, HARBOR_COLUMNS = 13, HARBOR_ROWS = 9, HARBOR_VERTICES = HARBOR_COLUMNS * HARBOR_ROWS, HARBOR_INDICES = (HARBOR_COLUMNS - 1) * (HARBOR_ROWS - 1) * 6, HARBOR_DROPS = 512 };

// The meters between two vertices of the flag, and the seconds of an update.
static const float HARBOR_SPACING = 0.1F;
static const float HARBOR_UPDATE = 1.0F / 60.0F;

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of everything that it makes, the world with the flag and the water, where the ball stands in the water, and the memory that receives the places of the vertices and the drops.
typedef struct HarborState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[HARBOR_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject meshes;
    HaylenObject materials;
    HaylenObject worlds;
    HaylenObject cloths;
    HaylenObject fluids;
    HaylenOwner owner;
    HaylenHandle material;
    HaylenHandle world;
    HaylenHandle flag;
    HaylenHandle water;
    HaylenVec3 ball;
    varn_dataview* places;
} HarborState;

static HaylenString harborText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult harborMakeWorld(HarborState* state, HaylenError* error) {
    const HaylenGraphics3DMaterials3DTable* materials = (const HaylenGraphics3DMaterials3DTable*)state->materials.table;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DMaterials3DOptions material;
    HaylenGraphics3DRenderWorlds3DWorldOptions world;
    HaylenResult result = HAYLEN_RESULT_OK;
    materials->getDefaults(state->materials.self, &material);
    result = materials->create(state->materials.self, state->owner, &material, &state->material, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&world, 0, sizeof world);
    world.header.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE;
    return worlds->create(state->worlds.self, state->owner, &world, &state->world, error);
}

// Draws a mesh at the origin of the world, where the flag and the water stand.
static HaylenResult harborPlace(HarborState* state, HaylenHandle mesh, HaylenError* error) {
    static const HaylenMat4 origin = {{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}};
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DRenderWorlds3DOptions options;
    HaylenHandle instance = 0;
    worlds->getDefaults(state->worlds.self, &options);
    options.materials = &state->material;
    options.materialsCount = 1;
    return worlds->addMesh(state->worlds.self, state->world, mesh, origin, &options, state->owner, &instance, error);
}

// The rows of the sheet run down the pole and its columns away from it.
static HaylenResult harborMakeSheet(HarborState* state, HaylenHandle* sheet, HaylenError* error) {
    const HaylenGraphics3DMeshes3DTable* meshes = (const HaylenGraphics3DMeshes3DTable*)state->meshes.table;
    float positions[HARBOR_VERTICES * 3];
    uint16_t indices[HARBOR_INDICES];
    size_t count = 0;
    HaylenGraphics3DMeshes3DAttribute attribute;
    HaylenGraphics3DMeshes3DOptions options;
    for (size_t vertex = 0; vertex < HARBOR_VERTICES; ++vertex) {
        const size_t column = vertex % HARBOR_COLUMNS;
        const size_t row = vertex / HARBOR_COLUMNS;
        positions[vertex * 3] = (float)column * HARBOR_SPACING;
        positions[vertex * 3 + 1] = (float)row * -HARBOR_SPACING;
        positions[vertex * 3 + 2] = 0.0F;
        if (column + 1 < HARBOR_COLUMNS && row + 1 < HARBOR_ROWS) {
            const uint16_t corner = (uint16_t)vertex;
            const uint16_t below = (uint16_t)(vertex + HARBOR_COLUMNS);
            const uint16_t square[6] = {corner, below, (uint16_t)(below + 1), corner, (uint16_t)(below + 1), (uint16_t)(corner + 1)};
            memcpy(&indices[count], square, sizeof square);
            count += 6;
        }
    }

    memset(&attribute, 0, sizeof attribute);
    attribute.header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attribute.semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_POSITION;
    attribute.values.data = positions;
    attribute.values.size = sizeof positions;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE;
    options.vertexCount = HARBOR_VERTICES;
    options.attributes = &attribute;
    options.attributesCount = 1;
    options.indexType = HAYLEN_GPU_INDEX_TYPE_UINT16;
    options.indices.data = indices;
    options.indices.size = sizeof indices;
    options.generateNormals = true;
    options.keepData = true;
    return meshes->create(state->meshes.self, state->owner, &options, sheet, error);
}

// The pole holds the first vertex of each row. The CPU moves the flag, so the plugin reads where it is.
static HaylenResult harborHangFlag(HarborState* state, HaylenError* error) {
    const HaylenGraphics3DMeshes3DTable* meshes = (const HaylenGraphics3DMeshes3DTable*)state->meshes.table;
    const HaylenParticles3DCloths3DTable* cloths = (const HaylenParticles3DCloths3DTable*)state->cloths.table;
    HaylenParticles3DCloths3DOptions options;
    uint32_t pinned[HARBOR_ROWS];
    HaylenHandle sheet = 0;
    HaylenHandle mesh = 0;
    HaylenResult result = harborMakeSheet(state, &sheet, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    for (uint32_t row = 0; row < HARBOR_ROWS; ++row) {
        pinned[row] = row * HARBOR_COLUMNS;
    }

    cloths->getDefaults(state->cloths.self, &options);
    options.mesh = sheet;
    options.pinned = pinned;
    options.pinnedCount = HARBOR_ROWS;
    options.simulation = HAYLEN_PARTICLES3D_SIMULATION_MODE3D_CPU;
    options.gusts = 0.0F;
    result = cloths->create(state->cloths.self, state->owner, &options, &state->flag, error);
    meshes->release(state->meshes.self, sheet, NULL);
    if (result == HAYLEN_RESULT_OK) {
        result = cloths->getMesh(state->cloths.self, state->flag, state->owner, &mesh, error);
    }

    return result == HAYLEN_RESULT_OK ? harborPlace(state, mesh, error) : result;
}

static HaylenResult harborBlow(void* self, HaylenVec3 wind, uint32_t updates, HaylenError* error) {
    const HarborState* state = (const HarborState*)self;
    const HaylenParticles3DCloths3DTable* cloths = (const HaylenParticles3DCloths3DTable*)state->cloths.table;
    HaylenResult result = cloths->setWind(state->cloths.self, state->flag, wind, error);
    for (uint32_t update = 0; update < updates && result == HAYLEN_RESULT_OK; ++update) {
        result = cloths->update(state->cloths.self, state->flag, HARBOR_UPDATE, error);
    }

    return result;
}

// The last vertex of the sheet is the corner.
static HaylenResult harborFindCorner(void* self, HaylenVec3* corner, HaylenError* error) {
    const HarborState* state = (const HarborState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenParticles3DCloths3DTable* cloths = (const HaylenParticles3DCloths3DTable*)state->cloths.table;
    HaylenBytes bytes = {0};
    uint32_t count = 0;
    HaylenResult result = cloths->readPositions(state->cloths.self, state->flag, state->places, &count, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, state->places, &bytes, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        memcpy(corner, (const float*)bytes.data + (count - 1) * 3, sizeof *corner);
    }

    return result;
}

// The drops are large, so few of them fill half of the box.
static HaylenResult harborPour(void* self, HaylenVec3 ball, float radius, HaylenError* error) {
    HarborState* state = (HarborState*)self;
    const HaylenParticles3DFluids3DTable* fluids = (const HaylenParticles3DFluids3DTable*)state->fluids.table;
    const HaylenBox3D box = {{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F}};
    const HaylenBox3D half = {{0.0F, 0.0F, 0.0F}, {0.5F, 1.0F, 1.0F}};
    const HaylenVec3 still = {0.0F, 0.0F, 0.0F};
    HaylenParticles3DFluids3DOptions options;
    HaylenParticles3DFluids3DObstacle obstacle;
    HaylenHandle mesh = 0;
    uint32_t count = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    fluids->getDefaults(state->fluids.self, &options);
    options.box = box;
    options.radius = 0.05F;
    options.method = HAYLEN_PARTICLES3D_FLUIDS3D_METHOD_MPM;
    options.simulation = HAYLEN_PARTICLES3D_SIMULATION_MODE3D_CPU;
    options.maxParticles = HARBOR_DROPS;
    result = fluids->create(state->fluids.self, state->owner, &options, &state->water, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&obstacle, 0, sizeof obstacle);
    obstacle.header.type = HAYLEN_PARTICLES3D_FLUIDS3D_OBSTACLE_TYPE;
    obstacle.position = ball;
    obstacle.radius = radius;
    state->ball = ball;
    result = fluids->setObstacles(state->fluids.self, state->water, &obstacle, 1, error);
    if (result == HAYLEN_RESULT_OK) {
        result = fluids->fill(state->fluids.self, state->water, half, still, &count, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = fluids->getMesh(state->fluids.self, state->water, state->owner, &mesh, error);
    }

    return result == HAYLEN_RESULT_OK ? harborPlace(state, mesh, error) : result;
}

static HaylenResult harborSettle(void* self, uint32_t updates, float* highest, float* nearest, HaylenError* error) {
    const HarborState* state = (const HarborState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenParticles3DFluids3DTable* fluids = (const HaylenParticles3DFluids3DTable*)state->fluids.table;
    HaylenBytes bytes = {0};
    const float* drops = NULL;
    uint32_t count = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (uint32_t update = 0; update < updates && result == HAYLEN_RESULT_OK; ++update) {
        result = fluids->update(state->fluids.self, state->water, HARBOR_UPDATE, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = fluids->readPositions(state->fluids.self, state->water, state->places, &count, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, state->places, &bytes, error);
    }

    *highest = 0.0F;
    *nearest = HUGE_VALF;
    drops = (const float*)bytes.data;
    for (uint32_t drop = 0; drop < count && result == HAYLEN_RESULT_OK; ++drop) {
        const float x = drops[drop * 3] - state->ball.x;
        const float y = drops[drop * 3 + 1] - state->ball.y;
        const float z = drops[drop * 3 + 2] - state->ball.z;
        *highest = fmaxf(*highest, drops[drop * 3 + 1]);
        *nearest = fminf(*nearest, sqrtf(x * x + y * y + z * z));
    }

    return result;
}

static void harborRetire(void* self) {
    HarborState* state = (HarborState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult harborStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    HarborState* state = (HarborState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->allocate(state->dataViews.self, sizeof(float) * 3 * HARBOR_DROPS, &state->places, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = harborMakeWorld(state, error);
    }

    return result == HAYLEN_RESULT_OK ? harborHangFlag(state, error) : result;
}

static void harborStop(void* self) {
    HarborState* state = (HarborState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    harborRetire(state);
    if (state->places != NULL) {
        views->release(state->dataViews.self, state->places, NULL);
        state->places = NULL;
    }
}

// Lets go of what a failed start left, and frees the state.
static void harborRelease(void* self) {
    harborStop(self);
    free(self);
}

static void harborRequire(HarborState* state, size_t index, const char* service, HaylenObject* resolved) {
    state->requirements[index].service = harborText(service);
    state->requirements[index].resolved = resolved;
}

// The state of each definition holds everything that the definition points to, which `harborRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_harbor(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestHarborTable table = {harborBlow, harborFindCorner, harborPour, harborSettle, harborRetire};
    HarborState* state = (HarborState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = harborText(TEST_HARBOR_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    harborRequire(state, 0, HAYLEN_CORE_LIFETIMES_SERVICE, &state->lifetimes);
    harborRequire(state, 1, HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, &state->dataViews);
    harborRequire(state, 2, HAYLEN_GRAPHICS3D_MESHES3D_SERVICE, &state->meshes);
    harborRequire(state, 3, HAYLEN_GRAPHICS3D_MATERIALS3D_SERVICE, &state->materials);
    harborRequire(state, 4, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SERVICE, &state->worlds);
    harborRequire(state, 5, HAYLEN_PARTICLES3D_CLOTHS3D_SERVICE, &state->cloths);
    harborRequire(state, 6, HAYLEN_PARTICLES3D_FLUIDS3D_SERVICE, &state->fluids);

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = harborText("c-harbor");
    definition->name = harborText("Harbor of C");
    definition->version = harborText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = HARBOR_REQUIREMENTS;
    definition->self = state;
    definition->start = harborStart;
    definition->stop = harborStop;
    definition->release = harborRelease;
    return HAYLEN_RESULT_OK;
}
