// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `e6ae375e2bdade4c7495269e429d229cbe995c2a244601d0d0ed1764fdb4cd53`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The generators of 3D content of the engine, which the built-in plugin `haylen.procedural3d` provides: the booleans that join, cut and intersect closed meshes, which plugins add, and the worlds of ground, tiles and blocks that it makes for plugins.

// What a boolean keeps of two solids.
enum HaylenProcedural3DBoolean3DOperation { HAYLEN_PROCEDURAL3D_BOOLEAN3D_OPERATION_UNION = 0, HAYLEN_PROCEDURAL3D_BOOLEAN3D_OPERATION_SUBTRACT = 1, HAYLEN_PROCEDURAL3D_BOOLEAN3D_OPERATION_INTERSECT = 2 };

// A closed mesh that the engine checked: every edge joins as many triangles in one direction as in the other, no triangle names a point twice, no two points share a position and the triangles face out of a space with a volume.
typedef struct HaylenProcedural3DBoolean3DSolid {
    HaylenStruct header;
    const HaylenVec3* points;
    size_t pointsCount;
    const uint32_t* corners;
    size_t cornersCount;
} HaylenProcedural3DBoolean3DSolid;

// The id of the type of `HaylenProcedural3DBoolean3DSolid`, the hash of `haylen.procedural3d.Boolean3D.Solid`.
static const uint64_t HAYLEN_PROCEDURAL3D_BOOLEAN3D_SOLID_TYPE = 0xD52E01FF3962222AULL;

// A point of the result.
typedef struct HaylenProcedural3DBoolean3DPoint {
    HaylenStruct header;
    HaylenVec3 position;
} HaylenProcedural3DBoolean3DPoint;

// The id of the type of `HaylenProcedural3DBoolean3DPoint`, the hash of `haylen.procedural3d.Boolean3D.Point`.
static const uint64_t HAYLEN_PROCEDURAL3D_BOOLEAN3D_POINT_TYPE = 0x23FB0BE4E6128677ULL;

// A triangle of the result, whose corners run counter-clockwise seen from outside.
typedef struct HaylenProcedural3DBoolean3DFace {
    HaylenStruct header;
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t source;
} HaylenProcedural3DBoolean3DFace;

// The id of the type of `HaylenProcedural3DBoolean3DFace`, the hash of `haylen.procedural3d.Boolean3D.Face`.
static const uint64_t HAYLEN_PROCEDURAL3D_BOOLEAN3D_FACE_TYPE = 0x6DA5A26073BAB656ULL;

// How a generator ended.
enum HaylenProcedural3DGenerators3DOutcome { HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_COMPLETED = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_UNSOLVED = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_FAILED = 2 };

// A side of a cell.
enum HaylenProcedural3DGenerators3DDirection { HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_RIGHT = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_UP = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_BACK = 2, HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_LEFT = 3, HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_DOWN = 4, HAYLEN_PROCEDURAL3D_GENERATORS3D_DIRECTION_FORWARD = 5 };

// The noise of each octave.
enum HaylenProcedural3DGenerators3DNoiseBasis { HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_BASIS_PERLIN = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_BASIS_SIMPLEX = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_BASIS_VALUE = 2 };

// How each octave shapes its noise before the sum.
enum HaylenProcedural3DGenerators3DNoiseFractal { HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_FRACTAL_FBM = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_FRACTAL_BILLOW = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_FRACTAL_RIDGED = 2, HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_FRACTAL_PING_PONG = 3 };

// A grid of heights.
typedef struct HaylenProcedural3DGenerators3DHeights {
    HaylenStruct header;
    int32_t width;
    int32_t depth;
    float spacing;
    const float* heights;
    size_t heightsCount;
} HaylenProcedural3DGenerators3DHeights;

// The id of the type of `HaylenProcedural3DGenerators3DHeights`, the hash of `haylen.procedural3d.Generators3D.Heights`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE = 0x3E0442EF6B3C9B57ULL;

// A box of cells that each hold a tile, the cells along `x` next to each other, then the rows along `y` and then the layers along `z`.
typedef struct HaylenProcedural3DGenerators3DTileGrid {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    int32_t depth;
    const int32_t* tiles;
    size_t tilesCount;
    const int32_t* turns;
    size_t turnsCount;
} HaylenProcedural3DGenerators3DTileGrid;

// The id of the type of `HaylenProcedural3DGenerators3DTileGrid`, the hash of `haylen.procedural3d.Generators3D.TileGrid`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_GRID_TYPE = 0x3D24BEA63512E7E1ULL;

// A box of blocks in the order of `TileGrid`.
typedef struct HaylenProcedural3DGenerators3DBlocks {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    int32_t depth;
    const int32_t* blocks;
    size_t blocksCount;
} HaylenProcedural3DGenerators3DBlocks;

// The id of the type of `HaylenProcedural3DGenerators3DBlocks`, the hash of `haylen.procedural3d.Generators3D.Blocks`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCKS_TYPE = 0x5399F2BD9AE12897ULL;

// Noise in the space of the world.
typedef struct HaylenProcedural3DGenerators3DNoise {
    HaylenStruct header;
    uint64_t seed;
    float frequency;
    uint32_t basis;
    uint32_t fractal;
    int32_t octaves;
    float lacunarity;
    float gain;
    float pingPongStrength;
} HaylenProcedural3DGenerators3DNoise;

// The id of the type of `HaylenProcedural3DGenerators3DNoise`, the hash of `haylen.procedural3d.Generators3D.Noise`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_TYPE = 0x3E7071F38E56A135ULL;

// Drops of rain that run downhill, take ground where they run fast and leave it where they slow down.
typedef struct HaylenProcedural3DGenerators3DRain {
    HaylenStruct header;
    uint64_t seed;
    int32_t drops;
    int32_t steps;
    float inertia;
    float capacity;
    float erosion;
    float deposition;
    float gravity;
    int32_t radius;
} HaylenProcedural3DGenerators3DRain;

// The id of the type of `HaylenProcedural3DGenerators3DRain`, the hash of `haylen.procedural3d.Generators3D.Rain`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_RAIN_TYPE = 0x488A91F99199F4BFULL;

// Ground that slides where it stands too steep, which turns cliffs into slopes of rubble.
typedef struct HaylenProcedural3DGenerators3DSlides {
    HaylenStruct header;
    int32_t passes;
    float restAngle;
    float rate;
} HaylenProcedural3DGenerators3DSlides;

// The id of the type of `HaylenProcedural3DGenerators3DSlides`, the hash of `haylen.procedural3d.Generators3D.Slides`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_SLIDES_TYPE = 0xD47822EACE6F434BULL;

// What wears the ground, the rain before the slides.
typedef struct HaylenProcedural3DGenerators3DErosionOptions {
    HaylenStruct header;
    HaylenProcedural3DGenerators3DRain rain;
    HaylenProcedural3DGenerators3DSlides slides;
} HaylenProcedural3DGenerators3DErosionOptions;

// The id of the type of `HaylenProcedural3DGenerators3DErosionOptions`, the hash of `haylen.procedural3d.Generators3D.ErosionOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE = 0xA07568B373285DD4ULL;

// Worn ground, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DEroded {
    HaylenStruct header;
    uint32_t outcome;
    const float* heights;
    size_t heightsCount;
    const float* worn;
    size_t wornCount;
    const float* settled;
    size_t settledCount;
    HaylenString message;
} HaylenProcedural3DGenerators3DEroded;

// The id of the type of `HaylenProcedural3DGenerators3DEroded`, the hash of `haylen.procedural3d.Generators3D.Eroded`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_ERODED_TYPE = 0x018C859824F605C0ULL;

// A name for each side of a tile as it stands without a turn, or of a box, where an empty text is no name.
typedef struct HaylenProcedural3DGenerators3DSides {
    HaylenStruct header;
    HaylenString right;
    HaylenString up;
    HaylenString back;
    HaylenString left;
    HaylenString down;
    HaylenString forward;
} HaylenProcedural3DGenerators3DSides;

// The id of the type of `HaylenProcedural3DGenerators3DSides`, the hash of `haylen.procedural3d.Generators3D.Sides`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_SIDES_TYPE = 0x78AAA089517D7523ULL;

// A tile that the box may hold.
typedef struct HaylenProcedural3DGenerators3DTile {
    HaylenStruct header;
    HaylenProcedural3DGenerators3DSides sides;
    int32_t turns;
    float weight;
} HaylenProcedural3DGenerators3DTile;

// The id of the type of `HaylenProcedural3DGenerators3DTile`, the hash of `haylen.procedural3d.Generators3D.Tile`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_TYPE = 0xF724DF0B9E66CD55ULL;

// Two names of sides that fit each other besides themselves, such as `wall` and `air`.
typedef struct HaylenProcedural3DGenerators3DConnection {
    HaylenStruct header;
    HaylenString first;
    HaylenString second;
} HaylenProcedural3DGenerators3DConnection;

// The id of the type of `HaylenProcedural3DGenerators3DConnection`, the hash of `haylen.procedural3d.Generators3D.Connection`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CONNECTION_TYPE = 0x9069BCBD33BD8F25ULL;

// Two tiles that may sit next to each other, which holds from both of them.
typedef struct HaylenProcedural3DGenerators3DPair {
    HaylenStruct header;
    int32_t first;
    int32_t firstTurns;
    int32_t second;
    int32_t secondTurns;
    uint32_t direction;
} HaylenProcedural3DGenerators3DPair;

// The id of the type of `HaylenProcedural3DGenerators3DPair`, the hash of `haylen.procedural3d.Generators3D.Pair`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_PAIR_TYPE = 0x0784F1E8E446CE15ULL;

// The axes that something holds for.
typedef struct HaylenProcedural3DGenerators3DAxes {
    HaylenStruct header;
    bool x;
    bool y;
    bool z;
} HaylenProcedural3DGenerators3DAxes;

// The id of the type of `HaylenProcedural3DGenerators3DAxes`, the hash of `haylen.procedural3d.Generators3D.Axes`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_AXES_TYPE = 0x766F5B5980002364ULL;

// Which tiles may sit next to which: by the names on their sides, by a sample or by single pairs. Tiles are numbered from 0.
typedef struct HaylenProcedural3DGenerators3DTileRules {
    HaylenStruct header;
    const HaylenProcedural3DGenerators3DTile* tiles;
    size_t tilesCount;
    const HaylenProcedural3DGenerators3DConnection* connections;
    size_t connectionsCount;
    const HaylenString* oneSided;
    size_t oneSidedCount;
    const HaylenString* aligned;
    size_t alignedCount;
    HaylenProcedural3DGenerators3DTileGrid sample;
    const int32_t* sampleTurns;
    size_t sampleTurnsCount;
    const float* weights;
    size_t weightsCount;
    HaylenProcedural3DGenerators3DAxes periodicSample;
    bool turned;
    const HaylenProcedural3DGenerators3DPair* pairs;
    size_t pairsCount;
} HaylenProcedural3DGenerators3DTileRules;

// The id of the type of `HaylenProcedural3DGenerators3DTileRules`, the hash of `haylen.procedural3d.Generators3D.TileRules`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE = 0x8A66FD4CBA722A10ULL;

// The box that tiles fill, by the solver of wave function collapse.
typedef struct HaylenProcedural3DGenerators3DCollapseOptions {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    int32_t depth;
    HaylenProcedural3DGenerators3DAxes periodic;
    HaylenProcedural3DGenerators3DSides border;
    HaylenProcedural3DGenerators3DTileGrid fixed;
    int32_t attempts;
    uint64_t seed;
} HaylenProcedural3DGenerators3DCollapseOptions;

// The id of the type of `HaylenProcedural3DGenerators3DCollapseOptions`, the hash of `haylen.procedural3d.Generators3D.CollapseOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE = 0x3C8A055CBB75457CULL;

// A box of tiles, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DCollapsed {
    HaylenStruct header;
    uint32_t outcome;
    HaylenProcedural3DGenerators3DTileGrid grid;
    HaylenString message;
} HaylenProcedural3DGenerators3DCollapsed;

// The id of the type of `HaylenProcedural3DGenerators3DCollapsed`, the hash of `haylen.procedural3d.Generators3D.Collapsed`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSED_TYPE = 0x663E543B8AC2E5E2ULL;

// A layer of the ground, from the top of a column down.
typedef struct HaylenProcedural3DGenerators3DLayer {
    HaylenStruct header;
    int32_t block;
    int32_t thickness;
} HaylenProcedural3DGenerators3DLayer;

// The id of the type of `HaylenProcedural3DGenerators3DLayer`, the hash of `haylen.procedural3d.Generators3D.Layer`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_LAYER_TYPE = 0xDAD74C6C402808B2ULL;

// A block that noise writes into the ground, such as ore, or air for caves.
typedef struct HaylenProcedural3DGenerators3DVeins {
    HaylenStruct header;
    int32_t block;
    bool replacesOne;
    int32_t replaced;
    int32_t bottom;
    int32_t top;
    float level;
    HaylenProcedural3DGenerators3DNoise noise;
} HaylenProcedural3DGenerators3DVeins;

// The id of the type of `HaylenProcedural3DGenerators3DVeins`, the hash of `haylen.procedural3d.Generators3D.Veins`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_VEINS_TYPE = 0x5E1B5F721089CD0CULL;

// The box of blocks that the ground fills, a part of a world that boxes next to each other continue.
typedef struct HaylenProcedural3DGenerators3DBlockOptions {
    HaylenStruct header;
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t height;
    const HaylenProcedural3DGenerators3DLayer* layers;
    size_t layersCount;
    const HaylenProcedural3DGenerators3DVeins* veins;
    size_t veinsCount;
} HaylenProcedural3DGenerators3DBlockOptions;

// The id of the type of `HaylenProcedural3DGenerators3DBlockOptions`, the hash of `haylen.procedural3d.Generators3D.BlockOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE = 0xF776A6497855EF30ULL;

// A box of blocks, whose list stays valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DFilled {
    HaylenStruct header;
    uint32_t outcome;
    HaylenProcedural3DGenerators3DBlocks blocks;
    HaylenString message;
} HaylenProcedural3DGenerators3DFilled;

// The id of the type of `HaylenProcedural3DGenerators3DFilled`, the hash of `haylen.procedural3d.Generators3D.Filled`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_FILLED_TYPE = 0x42569BF50DBF6085ULL;

// Joins, cuts and intersects closed meshes. The engine checks both solids before it calls the boolean and gives the result its materials, normals and texture coordinates afterwards, from the triangle that each face of it comes from.
typedef struct HaylenProcedural3DBoolean3DTable {
    // Combines two solids and writes the points and the faces of the result, which are none for an empty one. The same solids give the same result on every platform. It runs on a worker, several at once, and fails with `invalid` for solids that it cannot combine.
    HaylenResult (*combine)(void* self, const HaylenProcedural3DBoolean3DSolid* first, const HaylenProcedural3DBoolean3DSolid* second, uint32_t operation, HaylenSink points, HaylenSink faces, HaylenError* error);
} HaylenProcedural3DBoolean3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenProcedural3DBooleans3DTable`.
static const char HAYLEN_PROCEDURAL3D_BOOLEANS3D_SERVICE[] = "haylen.procedural3d.Booleans3D";

// The booleans of meshes that plugins add, such as the optional built-in plugin `haylen.procedural3d.manifold`. The one added last combines the meshes of the app.
typedef struct HaylenProcedural3DBooleans3DTable {
    // Adds a boolean under the owner, which combines the meshes of the app until another one is added or it leaves. The object stays valid while it is added, and the call that removes it, or the end of its owner, returns once the calls that workers run inside it ended.
    HaylenResult (*add)(void* self, HaylenObject boolean, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a boolean.
    HaylenResult (*remove)(void* self, HaylenHandle boolean, HaylenError* error);
    // Returns the boolean that combines the meshes of the app, which is the one added last, such as one that a boolean of a plugin wraps.
    HaylenResult (*getLatest)(void* self, HaylenObject* result, HaylenError* error);
} HaylenProcedural3DBooleans3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenProcedural3DGenerators3DTable`.
static const char HAYLEN_PROCEDURAL3D_GENERATORS3D_SERVICE[] = "haylen.procedural3d.Generators3D";

// The generators of 3D worlds that make no mesh: ground that rain and slides wear, boxes of tiles that fit together and boxes of blocks. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
typedef struct HaylenProcedural3DGenerators3DTable {
    // Wears a grid of heights the way rain and gravity do. The outermost heights keep their place in the rain, so grids that share a side still meet there. Fails with `invalid` for another count of heights than the grid has.
    HaylenResult (*erode)(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DErosionOptions* options, HaylenOwner owner, HaylenCallback eroded, HaylenError* error);
    // Fills a box with tiles, so every pair of neighbors follows the rules, such as the rooms and stairs of a building or the streets of a town. Fails with `invalid` for a sample or a fixed box whose lists do not have its size.
    HaylenResult (*collapseTiles)(void* self, const HaylenProcedural3DGenerators3DTileRules* rules, const HaylenProcedural3DGenerators3DCollapseOptions* options, HaylenOwner owner, HaylenCallback collapsed, HaylenError* error);
    // Fills a box with the blocks of a ground: each column up to its height, in layers from the top down, and then the veins. Each sample of the heights is one column, and the spacing is the side of a block. Fails with `invalid` for another count of heights than the grid has.
    HaylenResult (*fillBlocks)(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DBlockOptions* options, HaylenOwner owner, HaylenCallback filled, HaylenError* error);
} HaylenProcedural3DGenerators3DTable;

#ifdef __cplusplus
}
#endif
