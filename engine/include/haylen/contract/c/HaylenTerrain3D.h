// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `74abb49aa11951a19996025ff12e7fceabc40c64df6c67d2e49ef07fd9a474e8`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The grounds of 3D worlds, which the built-in plugin `haylen.terrain3d` provides: terrains of heights with paint layers, density maps and holes, the sources of the tiles of large worlds, and the maps of tiles in a 3D grid with their tilesets, which plugins of every language make, read and change by their handles, in meters.

// What a brush does.
enum HaylenTerrain3DTerrains3DBrushKind { HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_RAISE = 0, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_LOWER = 1, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_SMOOTH = 2, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_FLATTEN = 3, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_PAINT = 4, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_DENSITY = 5, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_HOLE = 6, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_KIND_FILL = 7 };

// How `create` makes a terrain. A struct of zeros is the terrain of `terrain3d.newTerrain` without options.
typedef struct HaylenTerrain3DTerrains3DOptions {
    HaylenStruct header;
    uint32_t resolution;
    float size;
    float height;
    HaylenVec3 position;
    uint32_t chunkCells;
    uint32_t layers;
    uint32_t densityMaps;
} HaylenTerrain3DTerrains3DOptions;

// The id of the type of `HaylenTerrain3DTerrains3DOptions`, the hash of `haylen.terrain3d.Terrains3D.Options`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_OPTIONS_TYPE = 0x545DCC266CB4935BULL;

// What a terrain is now.
typedef struct HaylenTerrain3DTerrains3DDescription {
    HaylenStruct header;
    HaylenTerrain3DTerrains3DOptions options;
    float spacing;
    HaylenBox3D bounds;
    uint32_t holes;
    uint32_t revision;
    uint32_t shapeRevision;
} HaylenTerrain3DTerrains3DDescription;

// The id of the type of `HaylenTerrain3DTerrains3DDescription`, the hash of `haylen.terrain3d.Terrains3D.Description`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_DESCRIPTION_TYPE = 0x9FBE97037AEB9613ULL;

// A block of samples.
typedef struct HaylenTerrain3DTerrains3DRegion {
    HaylenStruct header;
    uint32_t column;
    uint32_t row;
    uint32_t columns;
    uint32_t rows;
} HaylenTerrain3DTerrains3DRegion;

// The id of the type of `HaylenTerrain3DTerrains3DRegion`, the hash of `haylen.terrain3d.Terrains3D.Region`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_REGION_TYPE = 0x022F2DAE91D8A797ULL;

// The samples of a region, row by row from the smallest z, each kind in a view of its own, or null to leave that kind out.
typedef struct HaylenTerrain3DTerrains3DSamples {
    HaylenStruct header;
    varn_dataview* heights;
    varn_dataview* holes;
    varn_dataview* weights;
    varn_dataview* density;
} HaylenTerrain3DTerrains3DSamples;

// The id of the type of `HaylenTerrain3DTerrains3DSamples`, the hash of `haylen.terrain3d.Terrains3D.Samples`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE = 0x05E3E0494804EC5AULL;

// A brush over a circle.
typedef struct HaylenTerrain3DTerrains3DBrush {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec2 center;
    float radius;
    float strength;
    float falloff;
    float target;
    uint32_t layer;
} HaylenTerrain3DTerrains3DBrush;

// The id of the type of `HaylenTerrain3DTerrains3DBrush`, the hash of `haylen.terrain3d.Terrains3D.Brush`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_TYPE = 0x16AC23485150877DULL;

// Where a ray meets a terrain.
typedef struct HaylenTerrain3DTerrains3DHit {
    HaylenStruct header;
    bool hit;
    HaylenVec3 point;
    HaylenVec3 normal;
    float distance;
} HaylenTerrain3DTerrains3DHit;

// The id of the type of `HaylenTerrain3DTerrains3DHit`, the hash of `haylen.terrain3d.Terrains3D.Hit`.
static const uint64_t HAYLEN_TERRAIN3D_TERRAINS3D_HIT_TYPE = 0x0DEB8F1983387E00ULL;

// What a tile collides with.
enum HaylenTerrain3DTilesets3DCollider { HAYLEN_TERRAIN3D_TILESETS3D_COLLIDER_NONE = 0, HAYLEN_TERRAIN3D_TILESETS3D_COLLIDER_BOX = 1, HAYLEN_TERRAIN3D_TILESETS3D_COLLIDER_HULL = 2, HAYLEN_TERRAIN3D_TILESETS3D_COLLIDER_MESH = 3 };

// A tile. Its space has the middle of the floor of its cell as the origin and y up. The tileset keeps the meshes and the materials after their handles are released.
typedef struct HaylenTerrain3DTilesets3DTile {
    HaylenStruct header;
    HaylenString name;
    HaylenHandle mesh;
    const HaylenHandle* materials;
    size_t materialsCount;
    HaylenMat4 transform;
    bool castsShadows;
    uint32_t collider;
    HaylenHandle colliderMesh;
    float friction;
    float restitution;
    bool navigable;
    HaylenHandle navigationMesh;
    HaylenString area;
} HaylenTerrain3DTilesets3DTile;

// The id of the type of `HaylenTerrain3DTilesets3DTile`, the hash of `haylen.terrain3d.Tilesets3D.Tile`.
static const uint64_t HAYLEN_TERRAIN3D_TILESETS3D_TILE_TYPE = 0x9055BEC07C4AFB82ULL;

// What a tileset starts with.
typedef struct HaylenTerrain3DTilesets3DOptions {
    HaylenStruct header;
    const HaylenTerrain3DTilesets3DTile* tiles;
    size_t tilesCount;
} HaylenTerrain3DTilesets3DOptions;

// The id of the type of `HaylenTerrain3DTilesets3DOptions`, the hash of `haylen.terrain3d.Tilesets3D.Options`.
static const uint64_t HAYLEN_TERRAIN3D_TILESETS3D_OPTIONS_TYPE = 0xEB81B27846F95768ULL;

// What a tileset is now.
typedef struct HaylenTerrain3DTilesets3DDescription {
    HaylenStruct header;
    uint32_t tileCount;
    uint64_t revision;
} HaylenTerrain3DTilesets3DDescription;

// The id of the type of `HaylenTerrain3DTilesets3DDescription`, the hash of `haylen.terrain3d.Tilesets3D.Description`.
static const uint64_t HAYLEN_TERRAIN3D_TILESETS3D_DESCRIPTION_TYPE = 0x7FCE3A4803334B78ULL;

// How `create` makes a map.
typedef struct HaylenTerrain3DTileMaps3DOptions {
    HaylenStruct header;
    HaylenHandle tileset;
    HaylenVec3 cellSize;
} HaylenTerrain3DTileMaps3DOptions;

// The id of the type of `HaylenTerrain3DTileMaps3DOptions`, the hash of `haylen.terrain3d.TileMaps3D.Options`.
static const uint64_t HAYLEN_TERRAIN3D_TILE_MAPS3D_OPTIONS_TYPE = 0xBB36BDF278C38F42ULL;

// A box of cells.
typedef struct HaylenTerrain3DTileMaps3DRegion {
    HaylenStruct header;
    int32_t x;
    int32_t y;
    int32_t z;
    uint32_t width;
    uint32_t height;
    uint32_t depth;
} HaylenTerrain3DTileMaps3DRegion;

// The id of the type of `HaylenTerrain3DTileMaps3DRegion`, the hash of `haylen.terrain3d.TileMaps3D.Region`.
static const uint64_t HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE = 0x789F008D1EEE1A70ULL;

// The tiles of a region, the cells along x next to each other, then the rows along y and then the layers along z.
typedef struct HaylenTerrain3DTileMaps3DCells {
    HaylenStruct header;
    varn_dataview* tiles;
    varn_dataview* orientations;
} HaylenTerrain3DTileMaps3DCells;

// The id of the type of `HaylenTerrain3DTileMaps3DCells`, the hash of `haylen.terrain3d.TileMaps3D.Cells`.
static const uint64_t HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE = 0x9455B452E49D9959ULL;

// What a map is now.
typedef struct HaylenTerrain3DTileMaps3DDescription {
    HaylenStruct header;
    HaylenVec3 cellSize;
    HaylenTerrain3DTileMaps3DRegion extent;
    uint64_t revision;
} HaylenTerrain3DTileMaps3DDescription;

// The id of the type of `HaylenTerrain3DTileMaps3DDescription`, the hash of `haylen.terrain3d.TileMaps3D.Description`.
static const uint64_t HAYLEN_TERRAIN3D_TILE_MAPS3D_DESCRIPTION_TYPE = 0x02D7B4C92EBD9156ULL;

// The first cell with a tile that a ray enters, whatever the shape of the tile.
typedef struct HaylenTerrain3DTileMaps3DHit {
    HaylenStruct header;
    bool hit;
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t neighborX;
    int32_t neighborY;
    int32_t neighborZ;
    HaylenVec3 point;
    HaylenVec3 normal;
    float distance;
} HaylenTerrain3DTileMaps3DHit;

// The id of the type of `HaylenTerrain3DTileMaps3DHit`, the hash of `haylen.terrain3d.TileMaps3D.Hit`.
static const uint64_t HAYLEN_TERRAIN3D_TILE_MAPS3D_HIT_TYPE = 0x506DD4679C3CC7C1ULL;

// Where the ground of a large world comes from, such as the files of a survey, a format of a studio or a generator. The streams of an app ask it for the tiles around the viewer. The source stays valid while it is added.
typedef struct HaylenTerrain3DTileSource3DTable {
    // Writes the samples of a tile into its views, which stay valid for the call alone and hold a flat tile without holes that shows its first layer, so a source writes only the kinds that it has. Workers call it, several at once for tiles of their own, and it may read files and take its time. A tile whose call fails stays out until the viewer comes back to it, and the app hears the sentence.
    HaylenResult (*fill)(void* self, int32_t column, int32_t row, const HaylenTerrain3DTerrains3DOptions* tile, const HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error);
} HaylenTerrain3DTileSource3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTerrain3DTerrains3DTable`.
static const char HAYLEN_TERRAIN3D_TERRAINS3D_SERVICE[] = "haylen.terrain3d.Terrains3D";

// The terrains of plugins, each kept until it is released or its owner ends. The `terrain3d` component of a node draws a terrain and collides with it, and shows every change of its samples from the next frame. An asset type with the value `Terrain3D` hands one out as the asset `terrain3d` of a file of its own format.
typedef struct HaylenTerrain3DTerrains3DTable {
    // Makes a flat terrain, which `writeRegion` shapes.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenTerrain3DTerrains3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns what a terrain is now, such as to see by its revision whether something changed it.
    HaylenResult (*describe)(void* self, HaylenHandle terrain, HaylenTerrain3DTerrains3DDescription* result, HaylenError* error);
    // Moves the sample of the smallest x and z of a terrain that no component holds, such as with the origin of a large world.
    HaylenResult (*setPosition)(void* self, HaylenHandle terrain, HaylenVec3 position, HaylenError* error);
    // The `terrain3d` component of a node draws the terrain and collides with it, in place of what it had, or none for 0. The component moves the terrain to its node, and a saved node leaves it out. One component of a tree holds a terrain at a time.
    HaylenResult (*setOfComponent)(void* self, HaylenHandle terrain, uint64_t tree, uint64_t node, HaylenError* error);
    // Returns a handle of the terrain of the `terrain3d` component of a node, such as the one of a `.terrain3d` file, whose changes the component shows. It fails with `notFound` for a component without a terrain.
    HaylenResult (*getOfComponent)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Draws the `terrain3d` component of a node with a material in place of the file that its property `material` names.
    HaylenResult (*setMaterialOfComponent)(void* self, HaylenHandle material, uint64_t tree, uint64_t node, HaylenError* error);
    // Copies the samples of a region into views, each of the size that its kind takes. Every size is checked before anything is written.
    HaylenResult (*readRegion)(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DRegion* region, const HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error);
    // Writes the samples of a region. Every size and height is checked before a sample changes, and only the chunks that hold the region build again.
    HaylenResult (*writeRegion)(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DRegion* region, const HaylenTerrain3DTerrains3DSamples* samples, const HaylenTerrain3DTerrains3DSamples* before, HaylenError* error);
    // Returns the samples that a brush reaches, such as to read them before the brush changes them. A brush outside the terrain reaches a region without samples.
    HaylenResult (*findBrushed)(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DBrush* brush, HaylenTerrain3DTerrains3DRegion* result, HaylenError* error);
    // Applies a brush to a terrain.
    HaylenResult (*applyBrush)(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DBrush* brush, HaylenError* error);
    // Returns the height of the ground in the world at a point. It fails with `notFound` outside the terrain and over a hole.
    HaylenResult (*getHeight)(void* self, HaylenHandle terrain, float x, float z, float* result, HaylenError* error);
    // Returns the normal of the ground at a point. It fails with `notFound` outside the terrain and over a hole.
    HaylenResult (*getNormal)(void* self, HaylenHandle terrain, float x, float z, HaylenVec3* result, HaylenError* error);
    // Returns where a ray first meets the ground, from above or below.
    HaylenResult (*raycast)(void* self, HaylenHandle terrain, HaylenVec3 origin, HaylenVec3 direction, float maxDistance, HaylenTerrain3DTerrains3DHit* result, HaylenError* error);
    // Returns a terrain as an object of the registered type `Terrain3D`, which reaches a script as a terrain of `haylen.terrain3d`. The object is valid while the handle is, and a script keeps the terrain itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle terrain, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a terrain that a script or another plugin hands over as an object of the registered type `Terrain3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the terrain takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a terrain go. The component that holds it keeps it.
    HaylenResult (*release)(void* self, HaylenHandle terrain, HaylenError* error);
} HaylenTerrain3DTerrains3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTerrain3DTileSources3DTable`.
static const char HAYLEN_TERRAIN3D_TILE_SOURCES3D_SERVICE[] = "haylen.terrain3d.TileSources3D";

// The sources of terrain tiles that plugins add by name, such as `ocean-kit.sea-floor`. An app streams the tiles of a source around its viewer with `terrain3d.newStream`, or with `terrain3d::TerrainStream3D` in C++.
typedef struct HaylenTerrain3DTileSources3DTable {
    // Adds a source of tiles under a name and an owner. The source added last under a name answers for it, and the one before it answers again once that one left. The call that removes a source, or the end of its owner, returns once the calls that workers run inside it ended, and the tiles that it did not fill wait for the next source of the name.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source of tiles.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
} HaylenTerrain3DTileSources3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTerrain3DTilesets3DTable`.
static const char HAYLEN_TERRAIN3D_TILESETS3D_SERVICE[] = "haylen.terrain3d.Tilesets3D";

// The tilesets of plugins, the libraries of tiles that tile maps lay out: each tile a mesh with its materials, how it collides and what walkers make of it. A tile keeps its number, which counts from 0, so it changes in place and none leaves, and every map of the tileset shows a change in its next frame. An asset type with the value `Tileset3D` hands one out as the asset `tileset3d` of a file of its own format.
typedef struct HaylenTerrain3DTilesets3DTable {
    // Returns a tile without a name, a mesh and a collider, upright, that walkers cross as `ground`, which a plugin changes before it adds one.
    void (*getDefaults)(void* self, HaylenTerrain3DTilesets3DTile* result);
    // Makes a tileset.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenTerrain3DTilesets3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns what a tileset is now.
    HaylenResult (*describe)(void* self, HaylenHandle tileset, HaylenTerrain3DTilesets3DDescription* result, HaylenError* error);
    // Adds a tile and returns its number.
    HaylenResult (*addTile)(void* self, HaylenHandle tileset, const HaylenTerrain3DTilesets3DTile* tile, int32_t* result, HaylenError* error);
    // Replaces a tile, which keeps its number.
    HaylenResult (*setTile)(void* self, HaylenHandle tileset, int32_t number, const HaylenTerrain3DTilesets3DTile* tile, HaylenError* error);
    // Adds a tile for each node of a model that draws a mesh, named after the node, with the rotation and the scale that the node has in the model and without its place, so an artist lays the tiles out side by side in one file. When one of them does not fit, the call adds none.
    HaylenResult (*addModel)(void* self, HaylenHandle tileset, HaylenHandle model, const HaylenTerrain3DTilesets3DTile* values, HaylenError* error);
    // Returns the number of the tile of a name. It fails with `notFound` for a name that the tileset lacks.
    HaylenResult (*findTile)(void* self, HaylenHandle tileset, HaylenString name, int32_t* result, HaylenError* error);
    // Returns the name of a tile, such as to tell what the cells of a map hold.
    HaylenResult (*getTileName)(void* self, HaylenHandle tileset, int32_t number, HaylenString* result, HaylenError* error);
    // Returns a tileset as an object of the registered type `Tileset3D`, which reaches a script as a tileset of `haylen.terrain3d`. The object is valid while the handle is, and a script keeps the tileset itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle tileset, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a tileset that a script or another plugin hands over as an object of the registered type `Tileset3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the tileset takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a tileset go. The maps that lay it out keep it.
    HaylenResult (*release)(void* self, HaylenHandle tileset, HaylenError* error);
} HaylenTerrain3DTilesets3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTerrain3DTileMaps3DTable`.
static const char HAYLEN_TERRAIN3D_TILE_MAPS3D_SERVICE[] = "haylen.terrain3d.TileMaps3D";

// The maps of tiles of plugins, such as the rooms of a dungeon or what players build out of blocks, each kept until it is released or its owner ends. The `tileMap3d` component of a node draws a map and collides with it, and shows every change of its cells from the next frame. An asset type with the value `TileMap3D` hands one out as the asset `tileMap3d` of a file of its own format.
typedef struct HaylenTerrain3DTileMaps3DTable {
    // Makes an empty map, which `writeCells` fills.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenTerrain3DTileMaps3DOptions* options, HaylenHandle* result, HaylenError* error);
    // The `tileMap3d` component of a node draws the map and collides with it, in place of what it had, or none for 0. The component keeps the map at its node, and a saved node leaves it out. One component of a tree holds a map at a time.
    HaylenResult (*setOfComponent)(void* self, HaylenHandle map, uint64_t tree, uint64_t node, HaylenError* error);
    // Returns a handle of the map that the `tileMap3d` component of a node draws and collides with, such as the one of a `.tilemap3d` file, whose changes the component shows. It fails with `notFound` for a component without a map.
    HaylenResult (*getOfComponent)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns what a map is now, such as to see by its revision whether something changed it.
    HaylenResult (*describe)(void* self, HaylenHandle map, HaylenTerrain3DTileMaps3DDescription* result, HaylenError* error);
    // Returns a handle of the tileset of a map, such as to find a tile by its name.
    HaylenResult (*getTileset)(void* self, HaylenHandle map, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the first cell with a tile that a ray enters. A ray that starts inside one hits it at once.
    HaylenResult (*raycast)(void* self, HaylenHandle map, HaylenVec3 origin, HaylenVec3 direction, float maxDistance, HaylenTerrain3DTileMaps3DHit* result, HaylenError* error);
    // Copies the tiles of a region into views, each of the size that its kind takes. Every size is checked before anything is written.
    HaylenResult (*readCells)(void* self, HaylenHandle map, const HaylenTerrain3DTileMaps3DRegion* region, const HaylenTerrain3DTileMaps3DCells* cells, HaylenError* error);
    // Writes the tiles of a region, where -1 empties its cell. Every size, number and orientation is checked before a cell changes, and only the parts of the map that hold a changed cell build again. What `readCells` read before puts the region back.
    HaylenResult (*writeCells)(void* self, HaylenHandle map, const HaylenTerrain3DTileMaps3DRegion* region, const HaylenTerrain3DTileMaps3DCells* cells, HaylenError* error);
    // Returns a tile map as an object of the registered type `TileMap3D`, which reaches a script as a map of `haylen.terrain3d`. The object is valid while the handle is, and a script keeps the tile map itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a tile map that a script or another plugin hands over as an object of the registered type `TileMap3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the tile map takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a map go. The component that holds it keeps it.
    HaylenResult (*release)(void* self, HaylenHandle map, HaylenError* error);
} HaylenTerrain3DTileMaps3DTable;

#ifdef __cplusplus
}
#endif
