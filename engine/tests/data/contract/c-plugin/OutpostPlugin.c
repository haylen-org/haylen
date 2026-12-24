#include "OutpostPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenProcedural3D.h"

enum { OUTPOST_CONNECTIONS = 5, OUTPOST_CELLS = TEST_OUTPOST_HOUSE_SIDE * TEST_OUTPOST_HOUSE_FLOORS * TEST_OUTPOST_HOUSE_SIDE };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, the owner of its calls and what it made.
typedef struct OutpostState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[2];
    HaylenObject lifetimes;
    HaylenObject generators;
    HaylenOwner owner;
    TestOutpostWorld world;
} OutpostState;

static HaylenString outpostText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The text of an answer goes with its callback, so the plugin keeps a copy of what fits.
static void outpostKeep(OutpostState* state, HaylenString sentence) {
    const size_t size = sentence.size < TEST_OUTPOST_SENTENCE - 1 ? sentence.size : TEST_OUTPOST_SENTENCE - 1;
    if (size > 0) {
        memcpy(state->world.sentence, sentence.data, size);
    }

    state->world.sentence[size] = '\0';
}

static HaylenProcedural3DGenerators3DHeights outpostGround(const float* heights, int32_t width) {
    HaylenProcedural3DGenerators3DHeights ground;
    memset(&ground, 0, sizeof ground);
    ground.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE;
    ground.width = width;
    ground.depth = TEST_OUTPOST_SIDE;
    ground.spacing = 1.0F;
    ground.heights = heights;
    ground.heightsCount = (size_t)TEST_OUTPOST_SIDE * TEST_OUTPOST_SIDE;
    return ground;
}

static HaylenResult outpostHearBlocks(void* user, const HaylenStruct* arguments, HaylenError* error) {
    OutpostState* state = (OutpostState*)user;
    const HaylenProcedural3DGenerators3DFilled* filled = (const HaylenProcedural3DGenerators3DFilled*)arguments;
    (void)error;
    ++state->world.answers;
    state->world.blocksOutcome = filled->outcome;
    outpostKeep(state, filled->message);
    if (filled->blocks.blocksCount == sizeof state->world.blocks / sizeof state->world.blocks[0]) {
        memcpy(state->world.blocks, filled->blocks.blocks, sizeof state->world.blocks);
    }

    return HAYLEN_RESULT_OK;
}

// Turns the worn ground into grass over dirt over stone, with caves in the stone.
static HaylenResult outpostFillBlocks(OutpostState* state, HaylenError* error) {
    const HaylenProcedural3DGenerators3DTable* generators = (const HaylenProcedural3DGenerators3DTable*)state->generators.table;
    const HaylenProcedural3DGenerators3DHeights ground = outpostGround(state->world.ground, TEST_OUTPOST_SIDE);
    const HaylenCallback heard = {outpostHearBlocks, state, NULL};
    HaylenProcedural3DGenerators3DLayer layers[3];
    HaylenProcedural3DGenerators3DVeins caves;
    HaylenProcedural3DGenerators3DBlockOptions options;
    int32_t layer = 0;
    memset(layers, 0, sizeof layers);
    memset(&caves, 0, sizeof caves);
    memset(&options, 0, sizeof options);
    for (layer = 0; layer < 3; ++layer) {
        layers[layer].header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_LAYER_TYPE;
        layers[layer].block = TEST_OUTPOST_GRASS + layer;
        layers[layer].thickness = layer + 1;
    }

    caves.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_VEINS_TYPE;
    caves.replacesOne = true;
    caves.replaced = TEST_OUTPOST_STONE;
    caves.top = TEST_OUTPOST_LAYERS;
    caves.level = 0.3F;
    caves.noise.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_TYPE;
    caves.noise.seed = 5;
    caves.noise.frequency = 0.2F;
    caves.noise.basis = HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_BASIS_SIMPLEX;
    caves.noise.octaves = 1;
    caves.noise.lacunarity = 2.0F;
    caves.noise.gain = 0.5F;
    options.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE;
    options.height = TEST_OUTPOST_LAYERS;
    options.layers = layers;
    options.layersCount = 3;
    options.veins = &caves;
    options.veinsCount = 1;
    return generators->fillBlocks(state->generators.self, &ground, &options, state->owner, heard, error);
}

static HaylenResult outpostHearGround(void* user, const HaylenStruct* arguments, HaylenError* error) {
    OutpostState* state = (OutpostState*)user;
    const HaylenProcedural3DGenerators3DEroded* eroded = (const HaylenProcedural3DGenerators3DEroded*)arguments;
    ++state->world.answers;
    state->world.groundOutcome = eroded->outcome;
    outpostKeep(state, eroded->message);
    if (eroded->outcome != HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_COMPLETED) {
        return HAYLEN_RESULT_OK;
    }

    memcpy(state->world.ground, eroded->heights, sizeof state->world.ground);
    return outpostFillBlocks(state, error);
}

static HaylenResult outpostErode(OutpostState* state, int32_t width, HaylenError* error) {
    const HaylenProcedural3DGenerators3DTable* generators = (const HaylenProcedural3DGenerators3DTable*)state->generators.table;
    const HaylenProcedural3DGenerators3DHeights ground = outpostGround(state->world.hill, width);
    const HaylenCallback heard = {outpostHearGround, state, NULL};
    HaylenProcedural3DGenerators3DErosionOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE;
    options.rain.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_RAIN_TYPE;
    options.rain.seed = 11;
    options.rain.drops = 400;
    options.rain.steps = 32;
    options.rain.inertia = 0.05F;
    options.rain.capacity = 2.0F;
    options.rain.erosion = 0.3F;
    options.rain.deposition = 0.2F;
    options.rain.gravity = 1.0F;
    options.rain.radius = 2;
    options.slides.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_SLIDES_TYPE;
    return generators->erode(state->generators.self, &ground, &options, state->owner, heard, error);
}

static HaylenResult outpostMakeGround(void* self, HaylenError* error) {
    return outpostErode((OutpostState*)self, TEST_OUTPOST_SIDE, error);
}

static HaylenResult outpostMakeBrokenGround(void* self, HaylenError* error) {
    return outpostErode((OutpostState*)self, TEST_OUTPOST_SIDE + 1, error);
}

static HaylenResult outpostHearHouse(void* user, const HaylenStruct* arguments, HaylenError* error) {
    OutpostState* state = (OutpostState*)user;
    const HaylenProcedural3DGenerators3DCollapsed* collapsed = (const HaylenProcedural3DGenerators3DCollapsed*)arguments;
    (void)error;
    ++state->world.answers;
    state->world.houseOutcome = collapsed->outcome;
    outpostKeep(state, collapsed->message);
    if (collapsed->grid.tilesCount == sizeof state->world.house / sizeof state->world.house[0]) {
        memcpy(state->world.house, collapsed->grid.tiles, sizeof state->world.house);
    }

    return HAYLEN_RESULT_OK;
}

static HaylenProcedural3DGenerators3DSides outpostSides(const char* around, const char* above, const char* below) {
    HaylenProcedural3DGenerators3DSides sides;
    memset(&sides, 0, sizeof sides);
    sides.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_SIDES_TYPE;
    sides.right = outpostText(around);
    sides.back = outpostText(around);
    sides.left = outpostText(around);
    sides.forward = outpostText(around);
    sides.up = outpostText(above);
    sides.down = outpostText(below);
    return sides;
}

// Builds rooms that stand on the ground or on another room, around the cells that the box fixes, whose base fits only on the ground or on the floor of a room.
static HaylenResult outpostBuild(OutpostState* state, const int32_t* fixed, HaylenError* error) {
    static const char* const fits[OUTPOST_CONNECTIONS][2] = {{"wall", "air"}, {"floor", "air"}, {"air", "ground"}, {"base", "ground"}, {"base", "floor"}};
    const HaylenProcedural3DGenerators3DTable* generators = (const HaylenProcedural3DGenerators3DTable*)state->generators.table;
    const HaylenCallback heard = {outpostHearHouse, state, NULL};
    const HaylenString oneSided = outpostText("base");
    HaylenProcedural3DGenerators3DTile tiles[2];
    HaylenProcedural3DGenerators3DConnection connections[OUTPOST_CONNECTIONS];
    HaylenProcedural3DGenerators3DTileRules rules;
    HaylenProcedural3DGenerators3DCollapseOptions options;
    size_t index = 0;
    memset(tiles, 0, sizeof tiles);
    memset(connections, 0, sizeof connections);
    memset(&rules, 0, sizeof rules);
    memset(&options, 0, sizeof options);
    for (index = 0; index < 2; ++index) {
        tiles[index].header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_TYPE;
        tiles[index].turns = 1;
        tiles[index].weight = 1.0F;
    }

    tiles[0].sides = outpostSides("air", "air", "air");
    tiles[1].sides = outpostSides("wall", "floor", "base");
    for (index = 0; index < OUTPOST_CONNECTIONS; ++index) {
        connections[index].header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_CONNECTION_TYPE;
        connections[index].first = outpostText(fits[index][0]);
        connections[index].second = outpostText(fits[index][1]);
    }

    rules.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE;
    rules.tiles = tiles;
    rules.tilesCount = 2;
    rules.connections = connections;
    rules.connectionsCount = OUTPOST_CONNECTIONS;
    rules.oneSided = &oneSided;
    rules.oneSidedCount = 1;
    options.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE;
    options.width = TEST_OUTPOST_HOUSE_SIDE;
    options.height = TEST_OUTPOST_HOUSE_FLOORS;
    options.depth = TEST_OUTPOST_HOUSE_SIDE;
    options.border = outpostSides("", "air", "ground");
    options.fixed.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_GRID_TYPE;
    options.fixed.width = TEST_OUTPOST_HOUSE_SIDE;
    options.fixed.height = TEST_OUTPOST_HOUSE_FLOORS;
    options.fixed.depth = TEST_OUTPOST_HOUSE_SIDE;
    options.fixed.tiles = fixed;
    options.fixed.tilesCount = OUTPOST_CELLS;
    options.attempts = 10;
    options.seed = 4;
    return generators->collapseTiles(state->generators.self, &rules, &options, state->owner, heard, error);
}

static HaylenResult outpostBuildAround(OutpostState* state, int32_t below, HaylenError* error) {
    int32_t fixed[OUTPOST_CELLS];
    size_t index = 0;
    for (index = 0; index < OUTPOST_CELLS; ++index) {
        fixed[index] = -1;
    }

    // The first column holds a room on its highest floor, over what the caller puts below it.
    fixed[TEST_OUTPOST_HOUSE_SIDE] = below;
    fixed[2 * TEST_OUTPOST_HOUSE_SIDE] = 1;
    return outpostBuild(state, fixed, error);
}

static HaylenResult outpostBuildHouse(void* self, HaylenError* error) {
    return outpostBuildAround((OutpostState*)self, -1, error);
}

// Asks for a room that floats over air, which no tile allows.
static HaylenResult outpostBuildImpossibleHouse(void* self, HaylenError* error) {
    return outpostBuildAround((OutpostState*)self, 0, error);
}

static const TestOutpostWorld* outpostGetWorld(void* self) {
    const OutpostState* state = (const OutpostState*)self;
    return &state->world;
}

// The hill rises toward the middle of the ground, above three layers of stone.
static HaylenResult outpostStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    OutpostState* state = (OutpostState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    int32_t x = 0;
    int32_t z = 0;
    (void)kernel;
    for (z = 0; z < TEST_OUTPOST_SIDE; ++z) {
        for (x = 0; x < TEST_OUTPOST_SIDE; ++x) {
            const float across = (float)(x - TEST_OUTPOST_SIDE / 2);
            const float along = (float)(z - TEST_OUTPOST_SIDE / 2);
            state->world.hill[z * TEST_OUTPOST_SIDE + x] = 15.0F - 0.08F * (across * across + along * along);
        }
    }

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void outpostStop(void* self) {
    const OutpostState* state = (const OutpostState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void outpostRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `outpostRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_outpost(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestOutpostTable table = {outpostMakeGround, outpostBuildHouse, outpostBuildImpossibleHouse, outpostMakeBrokenGround, outpostGetWorld};
    OutpostState* state = (OutpostState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = outpostText(TEST_OUTPOST_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = outpostText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = outpostText(HAYLEN_PROCEDURAL3D_GENERATORS3D_SERVICE);
    state->requirements[1].resolved = &state->generators;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = outpostText("c-outpost");
    definition->name = outpostText("Outpost of C");
    definition->version = outpostText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->start = outpostStart;
    definition->stop = outpostStop;
    definition->release = outpostRelease;
    return HAYLEN_RESULT_OK;
}
