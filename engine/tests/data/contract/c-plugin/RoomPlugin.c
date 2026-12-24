#include "RoomPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenTerrain3D.h"

// The services that the plugin requires, the cells of a floor on a side, the corners of a slab and the indices of its triangles.
enum { ROOM_REQUIREMENTS = 6, ROOM_SIDE = 3, ROOM_CORNERS = 8, ROOM_INDICES = 36 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of everything that it makes, the map and the view of the tiles of a floor.
typedef struct RoomState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[ROOM_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject meshes;
    HaylenObject materials;
    HaylenObject tilesets;
    HaylenObject tileMaps;
    HaylenOwner owner;
    HaylenHandle map;
    int32_t slab;
} RoomState;

static HaylenString roomText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// A slab as wide as a cell and a quarter of a meter high, which stands on the floor of its cell and keeps its triangles for its collider.
static HaylenResult roomMakeMesh(const RoomState* state, HaylenHandle* mesh, HaylenError* error) {
    static const uint16_t indices[ROOM_INDICES] = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
    const HaylenGraphics3DMeshes3DTable* meshes = (const HaylenGraphics3DMeshes3DTable*)state->meshes.table;
    float positions[ROOM_CORNERS * 3];
    HaylenGraphics3DMeshes3DAttribute attribute;
    HaylenGraphics3DMeshes3DOptions options;
    for (size_t corner = 0; corner < ROOM_CORNERS; ++corner) {
        positions[corner * 3] = (corner & 4U) != 0 ? 0.5F : -0.5F;
        positions[corner * 3 + 1] = (corner & 2U) != 0 ? 0.25F : 0.0F;
        positions[corner * 3 + 2] = (corner & 1U) != 0 ? 0.5F : -0.5F;
    }

    memset(&attribute, 0, sizeof attribute);
    attribute.header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attribute.semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_POSITION;
    attribute.values.data = positions;
    attribute.values.size = sizeof positions;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE;
    options.vertexCount = ROOM_CORNERS;
    options.attributes = &attribute;
    options.attributesCount = 1;
    options.indexType = HAYLEN_GPU_INDEX_TYPE_UINT16;
    options.indices.data = indices;
    options.indices.size = sizeof indices;
    options.generateNormals = true;
    options.keepData = true;
    options.label = roomText("Slab of C");
    return meshes->create(state->meshes.self, state->owner, &options, mesh, error);
}

static HaylenResult roomMakeMaterial(const RoomState* state, HaylenHandle* material, HaylenError* error) {
    const HaylenGraphics3DMaterials3DTable* materials = (const HaylenGraphics3DMaterials3DTable*)state->materials.table;
    HaylenGraphics3DMaterials3DOptions options;
    materials->getDefaults(state->materials.self, &options);
    return materials->create(state->materials.self, state->owner, &options, material, error);
}

// The first tile is a wall that nothing draws, so the number of the slab is one that only its name tells.
static HaylenResult roomMakeTileset(RoomState* state, HaylenHandle* tileset, HaylenError* error) {
    const HaylenTerrain3DTilesets3DTable* tilesets = (const HaylenTerrain3DTilesets3DTable*)state->tilesets.table;
    HaylenTerrain3DTilesets3DTile tiles[2];
    HaylenTerrain3DTilesets3DOptions options;
    HaylenHandle mesh = 0;
    HaylenHandle material = 0;
    HaylenResult result = roomMakeMesh(state, &mesh, error);
    if (result == HAYLEN_RESULT_OK) {
        result = roomMakeMaterial(state, &material, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    tilesets->getDefaults(state->tilesets.self, &tiles[0]);
    tiles[1] = tiles[0];
    tiles[0].name = roomText("wall");
    tiles[1].name = roomText("slab");
    tiles[1].mesh = mesh;
    tiles[1].materials = &material;
    tiles[1].materialsCount = 1;
    tiles[1].collider = HAYLEN_TERRAIN3D_TILESETS3D_COLLIDER_BOX;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_TERRAIN3D_TILESETS3D_OPTIONS_TYPE;
    options.tiles = tiles;
    options.tilesCount = 2;
    result = tilesets->create(state->tilesets.self, state->owner, &options, tileset, error);
    return result == HAYLEN_RESULT_OK ? tilesets->findTile(state->tilesets.self, *tileset, roomText("slab"), &state->slab, error) : result;
}

// Fills a box of cells with slabs.
static HaylenResult roomLay(const RoomState* state, int32_t x, int32_t y, int32_t z, uint32_t side, HaylenError* error) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenTerrain3DTileMaps3DTable* maps = (const HaylenTerrain3DTileMaps3DTable*)state->tileMaps.table;
    int32_t tiles[ROOM_SIDE * ROOM_SIDE];
    const HaylenBytes laid = {tiles, sizeof(int32_t) * side * side};
    HaylenTerrain3DTileMaps3DRegion region;
    HaylenTerrain3DTileMaps3DCells cells;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (size_t cell = 0; cell < ROOM_SIDE * ROOM_SIDE; ++cell) {
        tiles[cell] = state->slab;
    }

    memset(&region, 0, sizeof region);
    region.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE;
    region.x = x;
    region.y = y;
    region.z = z;
    region.width = side;
    region.height = 1;
    region.depth = side;
    memset(&cells, 0, sizeof cells);
    cells.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE;
    result = views->allocate(state->dataViews.self, laid.size, &cells.tiles, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = views->write(state->dataViews.self, cells.tiles, 0, laid, error);
    if (result == HAYLEN_RESULT_OK) {
        result = maps->writeCells(state->tileMaps.self, state->map, &region, &cells, error);
    }

    views->release(state->dataViews.self, cells.tiles, NULL);
    return result;
}

static HaylenResult roomBuild(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    RoomState* state = (RoomState*)self;
    const HaylenTerrain3DTileMaps3DTable* maps = (const HaylenTerrain3DTileMaps3DTable*)state->tileMaps.table;
    HaylenTerrain3DTileMaps3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_OPTIONS_TYPE;
    result = roomMakeTileset(state, &options.tileset, error);
    if (result == HAYLEN_RESULT_OK) {
        result = maps->create(state->tileMaps.self, state->owner, &options, &state->map, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = roomLay(state, 0, 0, 0, ROOM_SIDE, error);
    }

    return result == HAYLEN_RESULT_OK ? maps->setOfComponent(state->tileMaps.self, state->map, tree, node, error) : result;
}

static HaylenResult roomStack(void* self, float x, float z, HaylenError* error) {
    const RoomState* state = (const RoomState*)self;
    const HaylenTerrain3DTileMaps3DTable* maps = (const HaylenTerrain3DTileMaps3DTable*)state->tileMaps.table;
    const HaylenVec3 origin = {x, 100.0F, z};
    const HaylenVec3 down = {0.0F, -1.0F, 0.0F};
    HaylenTerrain3DTileMaps3DHit hit;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&hit, 0, sizeof hit);
    hit.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_HIT_TYPE;
    result = maps->raycast(state->tileMaps.self, state->map, origin, down, 0.0F, &hit, error);
    if (result == HAYLEN_RESULT_OK && !hit.hit) {
        error->write(error->user, roomText("No tile lies under the place."), roomText(""));
        return HAYLEN_RESULT_NOT_FOUND;
    }

    return result == HAYLEN_RESULT_OK ? roomLay(state, hit.neighborX, hit.neighborY, hit.neighborZ, 1, error) : result;
}

static HaylenResult roomStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    RoomState* state = (RoomState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void roomStop(void* self) {
    RoomState* state = (RoomState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void roomRelease(void* self) {
    roomStop(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `roomRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_room(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestRoomTable table = {roomBuild, roomStack};
    RoomState* state = (RoomState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = roomText(TEST_ROOM_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = roomText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = roomText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[1].resolved = &state->dataViews;
    state->requirements[2].service = roomText(HAYLEN_GRAPHICS3D_MESHES3D_SERVICE);
    state->requirements[2].resolved = &state->meshes;
    state->requirements[3].service = roomText(HAYLEN_GRAPHICS3D_MATERIALS3D_SERVICE);
    state->requirements[3].resolved = &state->materials;
    state->requirements[4].service = roomText(HAYLEN_TERRAIN3D_TILESETS3D_SERVICE);
    state->requirements[4].resolved = &state->tilesets;
    state->requirements[5].service = roomText(HAYLEN_TERRAIN3D_TILE_MAPS3D_SERVICE);
    state->requirements[5].resolved = &state->tileMaps;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = roomText("c-room");
    definition->name = roomText("Room of C");
    definition->version = roomText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = ROOM_REQUIREMENTS;
    definition->self = state;
    definition->start = roomStart;
    definition->stop = roomStop;
    definition->release = roomRelease;
    return HAYLEN_RESULT_OK;
}
