// The command "haylen engine contract" generates this file from `engine/contract/tiled.json`, and the digest of the rest of the file is `b7ac6ea0bbb45dd3f2188b9d09fb9a202503824513241e405375026d6a10a989`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Tiled maps of the app, which the built-in plugin `haylen.tiled` provides: the `tiled` asset of `.tmj` maps, which plugins of every language load by their paths and read and change by their handles, their sizes, the cells of their tile layers, the objects of their object layers and their custom properties.

// The size of a map.
typedef struct HaylenTiledMaps2DInfo {
    HaylenStruct header;
    int32_t columns;
    int32_t rows;
    HaylenVec2 tileSize;
    bool infinite;
    uint64_t revision;
} HaylenTiledMaps2DInfo;

// The id of the type of `HaylenTiledMaps2DInfo`, the hash of `haylen.tiled.Maps2D.Info`.
static const uint64_t HAYLEN_TILED_MAPS2D_INFO_TYPE = 0xE2DA5D690FF9FD4DULL;

// A cell of the grid of a map.
typedef struct HaylenTiledMaps2DCell {
    HaylenStruct header;
    int32_t column;
    int32_t row;
} HaylenTiledMaps2DCell;

// The id of the type of `HaylenTiledMaps2DCell`, the hash of `haylen.tiled.Maps2D.Cell`.
static const uint64_t HAYLEN_TILED_MAPS2D_CELL_TYPE = 0xA3A523BCB6E0B7EDULL;

// An object of an object layer, with its template merged in.
typedef struct HaylenTiledMaps2DObject {
    HaylenStruct header;
    uint32_t id;
    HaylenString name;
    HaylenString type;
    HaylenVec2 position;
    HaylenVec2 size;
    float rotation;
    uint32_t gid;
    bool visible;
    HaylenVariant properties;
} HaylenTiledMaps2DObject;

// The id of the type of `HaylenTiledMaps2DObject`, the hash of `haylen.tiled.Maps2D.Object`.
static const uint64_t HAYLEN_TILED_MAPS2D_OBJECT_TYPE = 0x183F1F3E4A93CAD2ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenTiledMaps2DTable`.
static const char HAYLEN_TILED_MAPS2D_SERVICE[] = "haylen.tiled.Maps2D";

// The maps that plugins hold, each one an asset of the type `tiled` that the cache shares with every other load of its file and that stays loaded until it is released or its owner ends.
typedef struct HaylenTiledMaps2DTable {
    // Loads the map of a `.tmj` file of the package and its images without waiting, or takes it from the cache, and holds it until it is released or the owner ends. A map that downloads only when the app asks for it fails with `notFound` until a load in the background brought it.
    HaylenResult (*load)(void* self, HaylenString path, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets go of a map, which leaves the cache once nothing else holds it.
    HaylenResult (*release)(void* self, HaylenHandle map, HaylenError* error);
    // Returns a map as an object of the registered type `Map2D`, by which another service of the engine takes the map of a handle. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error);
    // Returns the size of a map.
    HaylenResult (*getInfo)(void* self, HaylenHandle map, HaylenTiledMaps2DInfo* result, HaylenError* error);
    // Returns the global id of the tile of a cell of a tile layer with its flip flags, or 0 for an empty cell.
    HaylenResult (*getTile)(void* self, HaylenHandle map, HaylenString layer, int32_t column, int32_t row, uint32_t* result, HaylenError* error);
    // Puts a tile into a cell of a tile layer, or empties the cell with 0, which every view of the map draws from its next frame.
    HaylenResult (*setTile)(void* self, HaylenHandle map, HaylenString layer, int32_t column, int32_t row, uint32_t gid, HaylenError* error);
    // Writes the objects of an object layer, or of every object layer, in the order of the map.
    HaylenResult (*getObjects)(void* self, HaylenHandle map, HaylenString layer, HaylenSink objects, HaylenError* error);
    // Returns the value of a custom property of a map, or null for a property that the map does not have.
    HaylenResult (*getProperty)(void* self, HaylenHandle map, HaylenString name, HaylenVariant* result, HaylenError* error);
    // Returns the position of a cell in pixels of the world: its top left corner, or the top corner of its diamond on an isometric map.
    HaylenResult (*cellToWorld)(void* self, HaylenHandle map, int32_t column, int32_t row, HaylenVec2* result, HaylenError* error);
    // Returns the cell under a position in pixels of the world, in the orientation of the map.
    HaylenResult (*worldToCell)(void* self, HaylenHandle map, HaylenVec2 position, HaylenTiledMaps2DCell* result, HaylenError* error);
} HaylenTiledMaps2DTable;

#ifdef __cplusplus
}
#endif
