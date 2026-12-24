// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `3f9dc7ef58a2ade2682b99eaace70972f5c55fb96b605c3fe406fb2089e47337`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The generators of 3D content of the engine, which the built-in plugin `haylen.procedural3d` provides: the booleans that join, cut and intersect closed meshes, which plugins add, and the ground, tiles, blocks, buildings, cities, trees and solids that it makes for plugins.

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

// The shape of the roof of a building.
enum HaylenProcedural3DGenerators3DRoofShape { HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_SHAPE_FLAT = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_SHAPE_GABLE = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_SHAPE_HIP = 2 };

// The shape of the crown of a tree inside its box.
enum HaylenProcedural3DGenerators3DCrownShape { HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_SHAPE_ELLIPSOID = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_SHAPE_CONE = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_SHAPE_BOX = 2 };

// What a shape does to the solid of a field.
enum HaylenProcedural3DGenerators3DFieldOperation { HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_OPERATION_ADD = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_OPERATION_SUBTRACT = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_OPERATION_INTERSECT = 2, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_OPERATION_PAINT = 3 };

// The form of a shape around its center.
enum HaylenProcedural3DGenerators3DFieldForm { HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_SPHERE = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_BOX = 1, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_CAPSULE = 2, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_CYLINDER = 3, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_TORUS = 4, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_PLANE = 5, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_FORM_NOISE = 6 };

// How the surface of a field becomes triangles.
enum HaylenProcedural3DGenerators3DSurfaceMethod { HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_METHOD_MARCHING_CUBES = 0, HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_METHOD_SURFACE_NETS = 1 };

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

// A closed outline on the ground, where the `x` of a point is `x` in the world and its `y` is `z`.
typedef struct HaylenProcedural3DGenerators3DOutline {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
} HaylenProcedural3DGenerators3DOutline;

// The id of the type of `HaylenProcedural3DGenerators3DOutline`, the hash of `haylen.procedural3d.Generators3D.Outline`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTLINE_TYPE = 0xA7692A65F0F391E9ULL;

// A range of the indices of a geometry that draws with one material.
typedef struct HaylenProcedural3DGenerators3DGroup {
    HaylenStruct header;
    uint32_t firstIndex;
    uint32_t indexCount;
    uint32_t material;
} HaylenProcedural3DGenerators3DGroup;

// The id of the type of `HaylenProcedural3DGenerators3DGroup`, the hash of `haylen.procedural3d.Generators3D.Group`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_GROUP_TYPE = 0x146D9F7B39D7A940ULL;

// The vertices and triangles that a generator built, in meters.
typedef struct HaylenProcedural3DGenerators3DGeometry {
    HaylenStruct header;
    const HaylenVec3* positions;
    size_t positionsCount;
    const HaylenVec3* normals;
    size_t normalsCount;
    const HaylenVec2* uvs;
    size_t uvsCount;
    const HaylenColor* colors;
    size_t colorsCount;
    const uint32_t* indices;
    size_t indicesCount;
    const HaylenProcedural3DGenerators3DGroup* groups;
    size_t groupsCount;
} HaylenProcedural3DGenerators3DGeometry;

// The id of the type of `HaylenProcedural3DGenerators3DGeometry`, the hash of `haylen.procedural3d.Generators3D.Geometry`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_GEOMETRY_TYPE = 0x0C8EFF2ACE0041D5ULL;

// A geometry, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DBuilt {
    HaylenStruct header;
    uint32_t outcome;
    HaylenProcedural3DGenerators3DGeometry geometry;
    HaylenString message;
} HaylenProcedural3DGenerators3DBuilt;

// The id of the type of `HaylenProcedural3DGenerators3DBuilt`, the hash of `haylen.procedural3d.Generators3D.Built`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILT_TYPE = 0x09E122DB1EF76B87ULL;

// The windows of a building. Every wall has as many beside each other as fit between its margins, in every floor.
typedef struct HaylenProcedural3DGenerators3DWindows {
    HaylenStruct header;
    HaylenVec2 size;
    float sill;
    float spacing;
    float margin;
    float depth;
    bool groundFloor;
} HaylenProcedural3DGenerators3DWindows;

// The id of the type of `HaylenProcedural3DGenerators3DWindows`, the hash of `haylen.procedural3d.Generators3D.Windows`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_WINDOWS_TYPE = 0x78D232E845DE709EULL;

// The roof of a building.
typedef struct HaylenProcedural3DGenerators3DRoof {
    HaylenStruct header;
    uint32_t shape;
    float parapetHeight;
    float parapetWidth;
    float pitch;
    float overhang;
    float thickness;
} HaylenProcedural3DGenerators3DRoof;

// The id of the type of `HaylenProcedural3DGenerators3DRoof`, the hash of `haylen.procedural3d.Generators3D.Roof`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_TYPE = 0xC352F7F9D793771BULL;

// A building over a floor plan.
typedef struct HaylenProcedural3DGenerators3DBuildingOptions {
    HaylenStruct header;
    const HaylenProcedural3DGenerators3DOutline* plan;
    size_t planCount;
    int32_t floors;
    float floorHeight;
    float groundFloorHeight;
    HaylenProcedural3DGenerators3DWindows windows;
    HaylenProcedural3DGenerators3DRoof roof;
} HaylenProcedural3DGenerators3DBuildingOptions;

// The id of the type of `HaylenProcedural3DGenerators3DBuildingOptions`, the hash of `haylen.procedural3d.Generators3D.BuildingOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILDING_OPTIONS_TYPE = 0x986017870CBAAAB9ULL;

// The land of a city and how its streets and lots cut it.
typedef struct HaylenProcedural3DGenerators3DCityOptions {
    HaylenStruct header;
    const HaylenVec2* outline;
    size_t outlineCount;
    float blockArea;
    float streetWidth;
    float avenueWidth;
    int32_t avenues;
    float sidewalk;
    float lotArea;
    float minLotWidth;
    float variation;
    float irregularity;
    uint64_t seed;
    bool ground;
    float curb;
} HaylenProcedural3DGenerators3DCityOptions;

// The id of the type of `HaylenProcedural3DGenerators3DCityOptions`, the hash of `haylen.procedural3d.Generators3D.CityOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_OPTIONS_TYPE = 0x41F8D8AE8376B910ULL;

// A straight street.
typedef struct HaylenProcedural3DGenerators3DCityStreet {
    HaylenStruct header;
    HaylenVec2 from;
    HaylenVec2 to;
    float width;
    const HaylenVec2* outline;
    size_t outlineCount;
} HaylenProcedural3DGenerators3DCityStreet;

// The id of the type of `HaylenProcedural3DGenerators3DCityStreet`, the hash of `haylen.procedural3d.Generators3D.CityStreet`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_STREET_TYPE = 0xB3CE04A6A40276BDULL;

// The land between the streets.
typedef struct HaylenProcedural3DGenerators3DCityBlock {
    HaylenStruct header;
    const HaylenVec2* outline;
    size_t outlineCount;
    const HaylenVec2* yard;
    size_t yardCount;
} HaylenProcedural3DGenerators3DCityBlock;

// The id of the type of `HaylenProcedural3DGenerators3DCityBlock`, the hash of `haylen.procedural3d.Generators3D.CityBlock`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_BLOCK_TYPE = 0x5CB0DA92A95AAC7BULL;

// A piece of the yard of a block, on which `meshBuilding` raises a building.
typedef struct HaylenProcedural3DGenerators3DCityLot {
    HaylenStruct header;
    const HaylenVec2* outline;
    size_t outlineCount;
    uint32_t block;
    uint32_t front;
} HaylenProcedural3DGenerators3DCityLot;

// The id of the type of `HaylenProcedural3DGenerators3DCityLot`, the hash of `haylen.procedural3d.Generators3D.CityLot`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_LOT_TYPE = 0x3D81A5B62BE3ED5DULL;

// A city, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DPlanned {
    HaylenStruct header;
    uint32_t outcome;
    const HaylenProcedural3DGenerators3DCityStreet* streets;
    size_t streetsCount;
    const HaylenProcedural3DGenerators3DCityBlock* blocks;
    size_t blocksCount;
    const HaylenProcedural3DGenerators3DCityLot* lots;
    size_t lotsCount;
    HaylenProcedural3DGenerators3DGeometry ground;
    HaylenString message;
} HaylenProcedural3DGenerators3DPlanned;

// The id of the type of `HaylenProcedural3DGenerators3DPlanned`, the hash of `haylen.procedural3d.Generators3D.Planned`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANNED_TYPE = 0xC622A95AD0A9A4C9ULL;

// How thick wood grows from its tips down.
typedef struct HaylenProcedural3DGenerators3DThickness {
    HaylenStruct header;
    float tipRadius;
    float exponent;
    float taper;
} HaylenProcedural3DGenerators3DThickness;

// The id of the type of `HaylenProcedural3DGenerators3DThickness`, the hash of `haylen.procedural3d.Generators3D.Thickness`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_THICKNESS_TYPE = 0x02DA8D664C29D919ULL;

// One text that a symbol turns into.
typedef struct HaylenProcedural3DGenerators3DPlantRule {
    HaylenStruct header;
    HaylenString symbol;
    HaylenString text;
    float weight;
} HaylenProcedural3DGenerators3DPlantRule;

// The id of the type of `HaylenProcedural3DGenerators3DPlantRule`, the hash of `haylen.procedural3d.Generators3D.PlantRule`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_RULE_TYPE = 0x82B4317F8EED4EC0ULL;

// The rules of a plant and the pen that draws their last text. The symbols of the pen are `F` for a step of wood, `f` for a step without wood, `+` and `-` for a turn left and right, `&` and `^` for a pitch down and up, `\` and `/` for a roll left and right, `|` for a turn around, `[` and `]` around a branch and `L` for a leaf.
typedef struct HaylenProcedural3DGenerators3DPlantOptions {
    HaylenStruct header;
    HaylenString axiom;
    const HaylenProcedural3DGenerators3DPlantRule* rules;
    size_t rulesCount;
    int32_t rounds;
    float angle;
    float step;
    float lengthScale;
    float angleVariation;
    float stepVariation;
    float bend;
    HaylenProcedural3DGenerators3DThickness thickness;
    uint64_t seed;
} HaylenProcedural3DGenerators3DPlantOptions;

// The id of the type of `HaylenProcedural3DGenerators3DPlantOptions`, the hash of `haylen.procedural3d.Generators3D.PlantOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_OPTIONS_TYPE = 0xBDEBF7D19C1AA0C8ULL;

// The room that the crown of a tree fills. Points of light fill it, every tip grows toward the points closest to it, and a point goes out once wood came near.
typedef struct HaylenProcedural3DGenerators3DCrownOptions {
    HaylenStruct header;
    HaylenBox3D crown;
    uint32_t shape;
    int32_t pointCount;
    const HaylenVec3* points;
    size_t pointsCount;
    HaylenVec3 root;
    float segmentLength;
    float influenceDistance;
    float killDistance;
    float lift;
    HaylenProcedural3DGenerators3DThickness thickness;
    uint64_t seed;
} HaylenProcedural3DGenerators3DCrownOptions;

// The id of the type of `HaylenProcedural3DGenerators3DCrownOptions`, the hash of `haylen.procedural3d.Generators3D.CrownOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_OPTIONS_TYPE = 0x9F081FE30AC15A0AULL;

// A point of the wood of a tree.
typedef struct HaylenProcedural3DGenerators3DTreeNode {
    HaylenStruct header;
    HaylenVec3 position;
    int32_t parent;
    float radius;
} HaylenProcedural3DGenerators3DTreeNode;

// The id of the type of `HaylenProcedural3DGenerators3DTreeNode`, the hash of `haylen.procedural3d.Generators3D.TreeNode`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_NODE_TYPE = 0xB9FBA08DF225E789ULL;

// A leaf of a tree that a rule placed.
typedef struct HaylenProcedural3DGenerators3DTreeLeaf {
    HaylenStruct header;
    uint32_t node;
    HaylenVec3 direction;
} HaylenProcedural3DGenerators3DTreeLeaf;

// The id of the type of `HaylenProcedural3DGenerators3DTreeLeaf`, the hash of `haylen.procedural3d.Generators3D.TreeLeaf`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_LEAF_TYPE = 0x2C52A981107EA129ULL;

// The wood of a tree with its leaves, from a generator or from the caller.
typedef struct HaylenProcedural3DGenerators3DTree {
    HaylenStruct header;
    const HaylenProcedural3DGenerators3DTreeNode* nodes;
    size_t nodesCount;
    const HaylenProcedural3DGenerators3DTreeLeaf* leaves;
    size_t leavesCount;
} HaylenProcedural3DGenerators3DTree;

// The id of the type of `HaylenProcedural3DGenerators3DTree`, the hash of `haylen.procedural3d.Generators3D.Tree`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_TYPE = 0x349D0E0BC17430C1ULL;

// A tree, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DGrown {
    HaylenStruct header;
    uint32_t outcome;
    HaylenProcedural3DGenerators3DTree tree;
    HaylenString message;
} HaylenProcedural3DGenerators3DGrown;

// The id of the type of `HaylenProcedural3DGenerators3DGrown`, the hash of `haylen.procedural3d.Generators3D.Grown`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_GROWN_TYPE = 0x1474BD7B39DDFAE8ULL;

// The leaves of a tree, flat cards with their stem at the bottom of their picture, along thin wood and wherever a rule placed one.
typedef struct HaylenProcedural3DGenerators3DLeaves {
    HaylenStruct header;
    int32_t cards;
    HaylenVec2 size;
    float spacing;
    float maxRadius;
    float tilt;
    float variation;
    float roundness;
} HaylenProcedural3DGenerators3DLeaves;

// The id of the type of `HaylenProcedural3DGenerators3DLeaves`, the hash of `haylen.procedural3d.Generators3D.Leaves`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_LEAVES_TYPE = 0xF4F51FE2698FBDBDULL;

// How the mesh of a tree looks.
typedef struct HaylenProcedural3DGenerators3DTreeMeshOptions {
    HaylenStruct header;
    int32_t sides;
    float minRadius;
    float barkLength;
    HaylenProcedural3DGenerators3DLeaves leaves;
    uint64_t seed;
} HaylenProcedural3DGenerators3DTreeMeshOptions;

// The id of the type of `HaylenProcedural3DGenerators3DTreeMeshOptions`, the hash of `haylen.procedural3d.Generators3D.TreeMeshOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_MESH_OPTIONS_TYPE = 0x9FD7817E51CE6E46ULL;

// How a block looks.
typedef struct HaylenProcedural3DGenerators3DBlockKind {
    HaylenStruct header;
    uint32_t top;
    uint32_t side;
    uint32_t bottom;
    HaylenColor color;
    bool transparent;
} HaylenProcedural3DGenerators3DBlockKind;

// The id of the type of `HaylenProcedural3DGenerators3DBlockKind`, the hash of `haylen.procedural3d.Generators3D.BlockKind`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_KIND_TYPE = 0x38D79D6EF9E9C230ULL;

// How the mesh of a box of blocks looks and where it lies.
typedef struct HaylenProcedural3DGenerators3DBlockMeshOptions {
    HaylenStruct header;
    int32_t x;
    int32_t y;
    int32_t z;
    float spacing;
    const HaylenProcedural3DGenerators3DBlockKind* kinds;
    size_t kindsCount;
    float occlusion;
    bool merged;
    bool bordered;
} HaylenProcedural3DGenerators3DBlockMeshOptions;

// The id of the type of `HaylenProcedural3DGenerators3DBlockMeshOptions`, the hash of `haylen.procedural3d.Generators3D.BlockMeshOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_MESH_OPTIONS_TYPE = 0x82069BE40564BDD3ULL;

// A solid of any form on a grid of samples, where each one holds its distance to the surface in meters, below 0 inside the solid. The samples lie in the order of `TileGrid`.
typedef struct HaylenProcedural3DGenerators3DField {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    int32_t depth;
    float spacing;
    HaylenVec3 origin;
    float band;
    const float* values;
    size_t valuesCount;
    const HaylenColor* colors;
    size_t colorsCount;
} HaylenProcedural3DGenerators3DField;

// The id of the type of `HaylenProcedural3DGenerators3DField`, the hash of `haylen.procedural3d.Generators3D.Field`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE = 0x07D667D2D6594343ULL;

// Noise that moves the surface of a shape out and in, sampled at the places of the world, so shapes side by side share it.
typedef struct HaylenProcedural3DGenerators3DRelief {
    HaylenStruct header;
    float amplitude;
    HaylenProcedural3DGenerators3DNoise noise;
} HaylenProcedural3DGenerators3DRelief;

// The id of the type of `HaylenProcedural3DGenerators3DRelief`, the hash of `haylen.procedural3d.Generators3D.Relief`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_RELIEF_TYPE = 0x6B15A76E07942EE4ULL;

// A shape around its center.
typedef struct HaylenProcedural3DGenerators3DFieldShape {
    HaylenStruct header;
    uint32_t form;
    HaylenVec3 center;
    HaylenQuat rotation;
    HaylenVec3 size;
    float rounding;
    float radius;
    float height;
    float tube;
    float level;
    HaylenProcedural3DGenerators3DRelief relief;
} HaylenProcedural3DGenerators3DFieldShape;

// The id of the type of `HaylenProcedural3DGenerators3DFieldShape`, the hash of `haylen.procedural3d.Generators3D.FieldShape`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_SHAPE_TYPE = 0xB7EF9E83AF9EE9CCULL;

// One edit of the solid of a field.
typedef struct HaylenProcedural3DGenerators3DFieldEdit {
    HaylenStruct header;
    uint32_t operation;
    HaylenProcedural3DGenerators3DFieldShape shape;
    float blend;
    bool painted;
    HaylenColor color;
} HaylenProcedural3DGenerators3DFieldEdit;

// The id of the type of `HaylenProcedural3DGenerators3DFieldEdit`, the hash of `haylen.procedural3d.Generators3D.FieldEdit`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_EDIT_TYPE = 0x496657048B1AD87FULL;

// The samples of a field after its edits, whose lists stay valid while the callback runs.
typedef struct HaylenProcedural3DGenerators3DEdited {
    HaylenStruct header;
    uint32_t outcome;
    const float* values;
    size_t valuesCount;
    const HaylenColor* colors;
    size_t colorsCount;
    bool changed;
    HaylenBox3D bounds;
    HaylenString message;
} HaylenProcedural3DGenerators3DEdited;

// The id of the type of `HaylenProcedural3DGenerators3DEdited`, the hash of `haylen.procedural3d.Generators3D.Edited`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_EDITED_TYPE = 0xA45905CCD47F9B34ULL;

// Which part of the surface of a field to build and how.
typedef struct HaylenProcedural3DGenerators3DSurfaceOptions {
    HaylenStruct header;
    uint32_t method;
    float level;
    bool limited;
    HaylenBox3D region;
} HaylenProcedural3DGenerators3DSurfaceOptions;

// The id of the type of `HaylenProcedural3DGenerators3DSurfaceOptions`, the hash of `haylen.procedural3d.Generators3D.SurfaceOptions`.
static const uint64_t HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_OPTIONS_TYPE = 0x4B01C252A16BE22EULL;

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

// The generators of 3D worlds: ground that rain and slides wear, boxes of tiles that fit together, boxes of blocks, buildings, cities, plants, trees and solids that shapes join and cut, with their meshes as plain lists of vertices and triangles. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
typedef struct HaylenProcedural3DGenerators3DTable {
    // Wears a grid of heights the way rain and gravity do. The outermost heights keep their place in the rain, so grids that share a side still meet there. Fails with `invalid` for another count of heights than the grid has.
    HaylenResult (*erode)(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DErosionOptions* options, HaylenOwner owner, HaylenCallback eroded, HaylenError* error);
    // Fills a box with tiles, so every pair of neighbors follows the rules, such as the rooms and stairs of a building or the streets of a town. Fails with `invalid` for a sample or a fixed box whose lists do not have its size.
    HaylenResult (*collapseTiles)(void* self, const HaylenProcedural3DGenerators3DTileRules* rules, const HaylenProcedural3DGenerators3DCollapseOptions* options, HaylenOwner owner, HaylenCallback collapsed, HaylenError* error);
    // Fills a box with the blocks of a ground: each column up to its height, in layers from the top down, and then the veins. Each sample of the heights is one column, and the spacing is the side of a block. Fails with `invalid` for another count of heights than the grid has.
    HaylenResult (*fillBlocks)(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DBlockOptions* options, HaylenOwner owner, HaylenCallback filled, HaylenError* error);
    // Raises a building with rows of windows and a roof over a floor plan, with the ground at 0 and the walls as the material 0, the windows as 1 and the roof as 2.
    HaylenResult (*meshBuilding)(void* self, const HaylenProcedural3DGenerators3DBuildingOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error);
    // Cuts the land of a city into streets, blocks and lots.
    HaylenResult (*planCity)(void* self, const HaylenProcedural3DGenerators3DCityOptions* options, HaylenOwner owner, HaylenCallback planned, HaylenError* error);
    // Grows a plant from rules that rewrite a text, as a fern or a bush repeats itself at every size. Fails with `invalid` for a rule whose symbol is not one character of ASCII.
    HaylenResult (*growPlant)(void* self, const HaylenProcedural3DGenerators3DPlantOptions* options, HaylenOwner owner, HaylenCallback grown, HaylenError* error);
    // Grows a tree whose branches spread evenly through the room of its crown.
    HaylenResult (*growTree)(void* self, const HaylenProcedural3DGenerators3DCrownOptions* options, HaylenOwner owner, HaylenCallback grown, HaylenError* error);
    // Wraps the wood of a tree in bark, the material 0, and gives it leaves, the material 1.
    HaylenResult (*meshTree)(void* self, const HaylenProcedural3DGenerators3DTree* tree, const HaylenProcedural3DGenerators3DTreeMeshOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error);
    // Builds the faces of a box of blocks that a player can see, with one group for each material. The texture coordinates count blocks. Fails with `invalid` for a list that does not have the size of its box.
    HaylenResult (*meshBlocks)(void* self, const HaylenProcedural3DGenerators3DBlocks* blocks, const HaylenProcedural3DGenerators3DBlockMeshOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error);
    // Joins shapes to the solid of a field, cuts them out of it or paints it with them, one edit after the other.
    HaylenResult (*editField)(void* self, const HaylenProcedural3DGenerators3DField* field, const HaylenProcedural3DGenerators3DFieldEdit* edits, size_t editsCount, HaylenOwner owner, HaylenCallback edited, HaylenError* error);
    // Turns the surface of the solid of a field into triangles with smooth normals, and with colors where the field has them. A solid that reaches the edge of the field stays open there.
    HaylenResult (*meshSurface)(void* self, const HaylenProcedural3DGenerators3DField* field, const HaylenProcedural3DGenerators3DSurfaceOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error);
} HaylenProcedural3DGenerators3DTable;

#ifdef __cplusplus
}
#endif
