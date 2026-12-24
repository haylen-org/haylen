// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `715724fa134e41de791e5280f9f675d35a4ddfb6d6398a1f5e05cedd2b0ad4d0`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The generators of 2D maps, which the built-in plugin `haylen.procedural2d` provides: caves, winding caves, dungeons of rooms, mazes, grids that follow the neighbors of a sample and the masks of autotiles, each a grid of cells that plugins of every language read, and the same seed always makes the same grid.

// How a dungeon lays out its rooms.
enum HaylenProcedural2DDungeonMethod2D { HAYLEN_PROCEDURAL2D_DUNGEON_METHOD2D_BSP = 0, HAYLEN_PROCEDURAL2D_DUNGEON_METHOD2D_PLACEMENT = 1 };

// How a maze carves its passages. Every maze is perfect, so exactly one path joins any two cells.
enum HaylenProcedural2DMazeAlgorithm2D { HAYLEN_PROCEDURAL2D_MAZE_ALGORITHM2D_BACKTRACKER = 0, HAYLEN_PROCEDURAL2D_MAZE_ALGORITHM2D_PRIM = 1, HAYLEN_PROCEDURAL2D_MAZE_ALGORITHM2D_KRUSKAL = 2 };

// A grid of cells by rows, where the maps of walls hold 1 for walls and 0 for floors.
typedef struct HaylenProcedural2DGenerators2DGrid {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    const int32_t* cells;
    size_t cellsCount;
} HaylenProcedural2DGenerators2DGrid;

// The id of the type of `HaylenProcedural2DGenerators2DGrid`, the hash of `haylen.procedural2d.Generators2D.Grid`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_GRID_TYPE = 0x353A696D32026E5FULL;

// How a cellular automaton grows a cave: random walls smoothed by counting the walls around each cell.
typedef struct HaylenProcedural2DGenerators2DCaveOptions {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    float fillChance;
    int32_t steps;
    int32_t birthLimit;
    int32_t survivalLimit;
    bool solidBorder;
    uint64_t seed;
} HaylenProcedural2DGenerators2DCaveOptions;

// The id of the type of `HaylenProcedural2DGenerators2DCaveOptions`, the hash of `haylen.procedural2d.Generators2D.CaveOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_CAVE_OPTIONS_TYPE = 0x2B3A167151CEA1A8ULL;

// How random walkers carve winding caves from the center until a share of the map is open. The outermost cells stay walls.
typedef struct HaylenProcedural2DGenerators2DWalkOptions {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    float coverage;
    int32_t walkers;
    int32_t maxSteps;
    uint64_t seed;
} HaylenProcedural2DGenerators2DWalkOptions;

// The id of the type of `HaylenProcedural2DGenerators2DWalkOptions`, the hash of `haylen.procedural2d.Generators2D.WalkOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_WALK_OPTIONS_TYPE = 0x60B20BDFC87317E8ULL;

// How a dungeon lays out rooms joined by corridors, so every room reaches every other one.
typedef struct HaylenProcedural2DGenerators2DDungeonOptions {
    HaylenStruct header;
    uint32_t method;
    int32_t width;
    int32_t height;
    int32_t minimumRoomSize;
    int32_t maximumRoomSize;
    int32_t minimumLeafSize;
    int32_t maximumRooms;
    int32_t roomAttempts;
    int32_t padding;
    uint64_t seed;
} HaylenProcedural2DGenerators2DDungeonOptions;

// The id of the type of `HaylenProcedural2DGenerators2DDungeonOptions`, the hash of `haylen.procedural2d.Generators2D.DungeonOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_DUNGEON_OPTIONS_TYPE = 0x3A4BFCF6FDD0C3E3ULL;

// A room of a dungeon, in cells.
typedef struct HaylenProcedural2DGenerators2DRoom {
    HaylenStruct header;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} HaylenProcedural2DGenerators2DRoom;

// The id of the type of `HaylenProcedural2DGenerators2DRoom`, the hash of `haylen.procedural2d.Generators2D.Room`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_ROOM_TYPE = 0x3E20CCCC7AE2D2DCULL;

// How a maze is carved.
typedef struct HaylenProcedural2DGenerators2DMazeOptions {
    HaylenStruct header;
    int32_t columns;
    int32_t rows;
    uint32_t algorithm;
    uint64_t seed;
} HaylenProcedural2DGenerators2DMazeOptions;

// The id of the type of `HaylenProcedural2DGenerators2DMazeOptions`, the hash of `haylen.procedural2d.Generators2D.MazeOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_MAZE_OPTIONS_TYPE = 0xD58A300AE450B28AULL;

// How a grid follows the neighbors of a sample, the simple tiled model of wave function collapse.
typedef struct HaylenProcedural2DGenerators2DCollapseOptions {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    bool periodic;
    int32_t attempts;
    uint64_t seed;
} HaylenProcedural2DGenerators2DCollapseOptions;

// The id of the type of `HaylenProcedural2DGenerators2DCollapseOptions`, the hash of `haylen.procedural2d.Generators2D.CollapseOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_COLLAPSE_OPTIONS_TYPE = 0x55EC14F0B2FDE45EULL;

// How the cells of one terrain turn into the variants of an autotile.
typedef struct HaylenProcedural2DGenerators2DAutotileOptions {
    HaylenStruct header;
    int32_t value;
    bool corners;
    bool edgesMatch;
} HaylenProcedural2DGenerators2DAutotileOptions;

// The id of the type of `HaylenProcedural2DGenerators2DAutotileOptions`, the hash of `haylen.procedural2d.Generators2D.AutotileOptions`.
static const uint64_t HAYLEN_PROCEDURAL2D_GENERATORS2D_AUTOTILE_OPTIONS_TYPE = 0xEAA44BB22FAF14CAULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenProcedural2DGenerators2DTable`.
static const char HAYLEN_PROCEDURAL2D_GENERATORS2D_SERVICE[] = "haylen.procedural2d.Generators2D";

// Makes the grids of 2D maps. The cells of a grid that a call answers stay valid until the next call of the service.
typedef struct HaylenProcedural2DGenerators2DTable {
    // Grows a cave with a cellular automaton.
    HaylenResult (*generateCave)(void* self, const HaylenProcedural2DGenerators2DCaveOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
    // Carves winding caves with random walkers.
    HaylenResult (*generateWalk)(void* self, const HaylenProcedural2DGenerators2DWalkOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
    // Lays out the rooms of a dungeon joined by corridors.
    HaylenResult (*generateDungeon)(void* self, HaylenSink rooms, const HaylenProcedural2DGenerators2DDungeonOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
    // Carves a perfect maze and draws it as `2 * columns + 1` by `2 * rows + 1` cells, where the cell of the column `x` and the row `y` of the maze lies at `2x + 1` and `2y + 1`.
    HaylenResult (*generateMaze)(void* self, const HaylenProcedural2DGenerators2DMazeOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
    // Fills a grid with the tiles of a sample, so every pair of neighbors is a pair that the sample holds and each tile appears about as often as in the sample. It fails with `failed` when every attempt ran into a contradiction.
    HaylenResult (*collapse)(void* self, const HaylenProcedural2DGenerators2DGrid* sample, const HaylenProcedural2DGenerators2DCollapseOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
    // Gives every cell of one terrain the variant of its neighbors of the same terrain, from 0 to 15 for the sides or from 0 to 46 for a blob set, and every other cell -1.
    HaylenResult (*autotile)(void* self, const HaylenProcedural2DGenerators2DGrid* terrain, const HaylenProcedural2DGenerators2DAutotileOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error);
} HaylenProcedural2DGenerators2DTable;

#ifdef __cplusplus
}
#endif
