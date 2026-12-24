// The command "haylen engine contract" generates this file from `engine/contract/spatial2d.json`, and the digest of the rest of the file is `917b2c62e10977fb293a8f22eaa1c1571bb3c415c0950290fc1525a077e10676`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The spatial indexes of 2D, which the built-in plugin `haylen.spatial2d` provides: the dynamic tree of boxes, the spatial hash, the k-d tree of circles and the quadtree, which plugins of every language make, fill and query by their handles, each entry known by an id of the plugin.

// The structure of an index.
enum HaylenSpatial2DIndexes2DStructure { HAYLEN_SPATIAL2D_INDEXES2D_STRUCTURE_AABB_TREE = 0, HAYLEN_SPATIAL2D_INDEXES2D_STRUCTURE_HASH_GRID = 1, HAYLEN_SPATIAL2D_INDEXES2D_STRUCTURE_KD_TREE = 2, HAYLEN_SPATIAL2D_INDEXES2D_STRUCTURE_QUAD_TREE = 3 };

// How an index is made.
typedef struct HaylenSpatial2DIndexes2DOptions {
    HaylenStruct header;
    uint32_t structure;
    float margin;
    float cellSize;
    HaylenRect bounds;
    uint32_t maxEntries;
    uint32_t maxDepth;
} HaylenSpatial2DIndexes2DOptions;

// The id of the type of `HaylenSpatial2DIndexes2DOptions`, the hash of `haylen.spatial2d.Indexes2D.Options`.
static const uint64_t HAYLEN_SPATIAL2D_INDEXES2D_OPTIONS_TYPE = 0x525A57041C357028ULL;

// An entry that a query found.
typedef struct HaylenSpatial2DIndexes2DEntry {
    HaylenStruct header;
    uint64_t id;
} HaylenSpatial2DIndexes2DEntry;

// The id of the type of `HaylenSpatial2DIndexes2DEntry`, the hash of `haylen.spatial2d.Indexes2D.Entry`.
static const uint64_t HAYLEN_SPATIAL2D_INDEXES2D_ENTRY_TYPE = 0xAD0137E4F24205FEULL;

// Where a ray meets the bounds of an entry. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.
typedef struct HaylenSpatial2DIndexes2DHit {
    HaylenStruct header;
    uint64_t id;
    HaylenVec2 point;
    HaylenVec2 normal;
    float distance;
} HaylenSpatial2DIndexes2DHit;

// The id of the type of `HaylenSpatial2DIndexes2DHit`, the hash of `haylen.spatial2d.Indexes2D.Hit`.
static const uint64_t HAYLEN_SPATIAL2D_INDEXES2D_HIT_TYPE = 0x164D91CA950F1057ULL;

// An entry near a point.
typedef struct HaylenSpatial2DIndexes2DNeighbor {
    HaylenStruct header;
    uint64_t id;
    float distance;
} HaylenSpatial2DIndexes2DNeighbor;

// The id of the type of `HaylenSpatial2DIndexes2DNeighbor`, the hash of `haylen.spatial2d.Indexes2D.Neighbor`.
static const uint64_t HAYLEN_SPATIAL2D_INDEXES2D_NEIGHBOR_TYPE = 0x98D07894DA82706CULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenSpatial2DIndexes2DTable`.
static const char HAYLEN_SPATIAL2D_INDEXES2D_SERVICE[] = "haylen.spatial2d.Indexes2D";

// The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
typedef struct HaylenSpatial2DIndexes2DTable {
    // Makes an empty index of a structure, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenSpatial2DIndexes2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of an index and its entries.
    HaylenResult (*release)(void* self, HaylenHandle index, HaylenError* error);
    // Adds an entry with its bounds to a tree of boxes, a spatial hash or a quadtree, or moves an entry that it holds.
    HaylenResult (*set)(void* self, HaylenHandle index, uint64_t id, HaylenRect bounds, HaylenError* error);
    // Sets every entry of a batch in order, as `set` does for each id with the bounds at the same place, and checks every entry before it sets any, so a batch with a wrong entry or with counts that differ changes nothing.
    HaylenResult (*setAll)(void* self, HaylenHandle index, const uint64_t* ids, size_t idsCount, const HaylenRect* bounds, size_t boundsCount, HaylenError* error);
    // Adds an entry with its circle to a k-d tree, or moves an entry that it holds, which takes effect when `build` runs.
    HaylenResult (*setCircle)(void* self, HaylenHandle index, uint64_t id, HaylenVec2 center, float radius, HaylenError* error);
    // Takes an entry out of an index, and returns whether the index held it.
    HaylenResult (*removeEntry)(void* self, HaylenHandle index, uint64_t id, bool* result, HaylenError* error);
    // Takes every entry out of an index.
    HaylenResult (*clear)(void* self, HaylenHandle index, HaylenError* error);
    // Builds a k-d tree again from its entries, in time proportional to n log n, so its changes take effect. Every other structure is always ready.
    HaylenResult (*build)(void* self, HaylenHandle index, HaylenError* error);
    // Returns how many entries an index holds.
    HaylenResult (*getCount)(void* self, HaylenHandle index, uint64_t* result, HaylenError* error);
    // Writes each entry whose bounds touch an area once, in ascending order of ids. A k-d tree changed since its last build fails with `invalid`, as every query of it does.
    HaylenResult (*query)(void* self, HaylenHandle index, HaylenRect area, HaylenSink entries, HaylenError* error);
    // Writes each entry whose bounds touch a circle once, in ascending order of ids.
    HaylenResult (*queryCircle)(void* self, HaylenHandle index, HaylenVec2 center, float radius, HaylenSink entries, HaylenError* error);
    // Writes each entry whose bounds hold a point once, in ascending order of ids.
    HaylenResult (*queryPoint)(void* self, HaylenHandle index, HaylenVec2 point, HaylenSink entries, HaylenError* error);
    // Writes the entries that a segment crosses, by distance and then by id.
    HaylenResult (*raycast)(void* self, HaylenHandle index, HaylenVec2 from, HaylenVec2 to, uint32_t limit, HaylenSink hits, HaylenError* error);
    // Writes the entries whose bounds lie within a distance of a point, closest first and then by id.
    HaylenResult (*nearest)(void* self, HaylenHandle index, HaylenVec2 point, uint32_t count, float maxDistance, HaylenSink neighbors, HaylenError* error);
} HaylenSpatial2DIndexes2DTable;

#ifdef __cplusplus
}
#endif
