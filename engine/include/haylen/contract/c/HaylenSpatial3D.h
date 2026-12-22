// The command "haylen engine contract" generates this file from `engine/contract/spatial3d.json`, and the digest of the rest of the file is `633801631ce0b8624adb41af0bf9eda8ee7d11cff393f5c61b01af579fd05c69`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The spatial indexes of 3D, which the built-in plugin `haylen.spatial3d` provides: the dynamic tree of boxes, the spatial hash, the k-d tree of spheres and the loose octree, which plugins of every language make, fill and query by their handles, each entry known by an id of the plugin, in meters.

// The structure of an index.
enum HaylenSpatial3DIndexes3DStructure { HAYLEN_SPATIAL3D_INDEXES3D_STRUCTURE_AABB_TREE = 0, HAYLEN_SPATIAL3D_INDEXES3D_STRUCTURE_HASH_GRID = 1, HAYLEN_SPATIAL3D_INDEXES3D_STRUCTURE_KD_TREE = 2, HAYLEN_SPATIAL3D_INDEXES3D_STRUCTURE_OCTREE = 3 };

// The range of depth in clip space that a projection writes.
enum HaylenSpatial3DIndexes3DDepthRange { HAYLEN_SPATIAL3D_INDEXES3D_DEPTH_RANGE_ZERO_TO_ONE = 0, HAYLEN_SPATIAL3D_INDEXES3D_DEPTH_RANGE_NEGATIVE_ONE_TO_ONE = 1 };

// How an index is made.
typedef struct HaylenSpatial3DIndexes3DOptions {
    HaylenStruct header;
    uint32_t structure;
    float margin;
    float cellSize;
    HaylenBox3D region;
    uint32_t maxEntries;
    uint32_t maxDepth;
    float looseness;
} HaylenSpatial3DIndexes3DOptions;

// The id of the type of `HaylenSpatial3DIndexes3DOptions`, the hash of `haylen.spatial3d.Indexes3D.Options`.
static const uint64_t HAYLEN_SPATIAL3D_INDEXES3D_OPTIONS_TYPE = 0x65EAF7FB83B7161CULL;

// An entry that a query found.
typedef struct HaylenSpatial3DIndexes3DEntry {
    HaylenStruct header;
    uint64_t id;
} HaylenSpatial3DIndexes3DEntry;

// The id of the type of `HaylenSpatial3DIndexes3DEntry`, the hash of `haylen.spatial3d.Indexes3D.Entry`.
static const uint64_t HAYLEN_SPATIAL3D_INDEXES3D_ENTRY_TYPE = 0xD6242CF01E48B93AULL;

// Where a ray meets the bounds of an entry. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.
typedef struct HaylenSpatial3DIndexes3DHit {
    HaylenStruct header;
    uint64_t id;
    HaylenVec3 point;
    HaylenVec3 normal;
    float distance;
} HaylenSpatial3DIndexes3DHit;

// The id of the type of `HaylenSpatial3DIndexes3DHit`, the hash of `haylen.spatial3d.Indexes3D.Hit`.
static const uint64_t HAYLEN_SPATIAL3D_INDEXES3D_HIT_TYPE = 0x31EE1F3105E9F1A3ULL;

// An entry near a point.
typedef struct HaylenSpatial3DIndexes3DNeighbor {
    HaylenStruct header;
    uint64_t id;
    float distance;
} HaylenSpatial3DIndexes3DNeighbor;

// The id of the type of `HaylenSpatial3DIndexes3DNeighbor`, the hash of `haylen.spatial3d.Indexes3D.Neighbor`.
static const uint64_t HAYLEN_SPATIAL3D_INDEXES3D_NEIGHBOR_TYPE = 0x93AEC3D759B45BD8ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenSpatial3DIndexes3DTable`.
static const char HAYLEN_SPATIAL3D_INDEXES3D_SERVICE[] = "haylen.spatial3d.Indexes3D";

// The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
typedef struct HaylenSpatial3DIndexes3DTable {
    // Makes an empty index of a structure, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenSpatial3DIndexes3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of an index and its entries.
    HaylenResult (*release)(void* self, HaylenHandle index, HaylenError* error);
    // Adds an entry with its bounds to a tree of boxes, a spatial hash or an octree, or moves an entry that it holds.
    HaylenResult (*set)(void* self, HaylenHandle index, uint64_t id, HaylenBox3D bounds, HaylenError* error);
    // Sets every entry of a batch in order, as `set` does for each id with the bounds at the same place, and checks every entry before it sets any, so a batch with a wrong entry or with counts that differ changes nothing.
    HaylenResult (*setAll)(void* self, HaylenHandle index, const uint64_t* ids, size_t idsCount, const HaylenBox3D* bounds, size_t boundsCount, HaylenError* error);
    // Adds an entry with its sphere to a k-d tree, or moves an entry that it holds, which takes effect when `build` runs.
    HaylenResult (*setSphere)(void* self, HaylenHandle index, uint64_t id, HaylenVec3 center, float radius, HaylenError* error);
    // Takes an entry out of an index, and returns whether the index held it.
    HaylenResult (*removeEntry)(void* self, HaylenHandle index, uint64_t id, bool* result, HaylenError* error);
    // Takes every entry out of an index.
    HaylenResult (*clear)(void* self, HaylenHandle index, HaylenError* error);
    // Builds a k-d tree again from its entries, in time proportional to n log n, so its changes take effect. Every other structure is always ready.
    HaylenResult (*build)(void* self, HaylenHandle index, HaylenError* error);
    // Returns how many entries an index holds.
    HaylenResult (*getCount)(void* self, HaylenHandle index, uint64_t* result, HaylenError* error);
    // Writes each entry whose bounds touch a box once, in ascending order of ids. A k-d tree changed since its last build fails with `invalid`, as every query of it does.
    HaylenResult (*query)(void* self, HaylenHandle index, HaylenBox3D area, HaylenSink entries, HaylenError* error);
    // Writes each entry whose bounds touch a sphere once, in ascending order of ids.
    HaylenResult (*querySphere)(void* self, HaylenHandle index, HaylenVec3 center, float radius, HaylenSink entries, HaylenError* error);
    // Writes each entry whose bounds hold a point once, in ascending order of ids.
    HaylenResult (*queryPoint)(void* self, HaylenHandle index, HaylenVec3 point, HaylenSink entries, HaylenError* error);
    // Writes each entry whose bounds the frustum of a camera does not hold wholly outside once, in ascending order of ids, so a plugin culls what the camera cannot see.
    HaylenResult (*queryFrustum)(void* self, HaylenHandle index, HaylenMat4 viewProjection, uint32_t depthRange, HaylenSink entries, HaylenError* error);
    // Writes the entries that a segment crosses, by distance and then by id.
    HaylenResult (*raycast)(void* self, HaylenHandle index, HaylenVec3 from, HaylenVec3 to, uint32_t limit, HaylenSink hits, HaylenError* error);
    // Writes the entries whose bounds lie within a distance of a point, closest first and then by id.
    HaylenResult (*nearest)(void* self, HaylenHandle index, HaylenVec3 point, uint32_t count, float maxDistance, HaylenSink neighbors, HaylenError* error);
} HaylenSpatial3DIndexes3DTable;

#ifdef __cplusplus
}
#endif
