// The command "haylen engine contract" generates this file from `engine/contract/lighting2d.json`, and the digest of the rest of the file is `daff0e801a8510a76cebc5ad33e2d4ede5c84c09a27491f4dcef28f2948528f9`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 2D lighting of the engine, which the built-in plugin `haylen.graphics2d` provides: the light that the nodes of a tree leave at a point. The lights of a scene are the components `light2d` and `occluder2d` of its nodes, which plugins add, change and remove through `haylen.nodes.Trees`, and a plugin lights a canvas of its own with `drawLight` and `drawOccluder` of `haylen.graphics2d.Canvases2D`.

// What asks for the light at a point.
typedef struct HaylenLighting2DLighting2DQuery {
    HaylenStruct header;
    HaylenColor ambient;
    uint32_t lightMask;
    int32_t layer;
    bool shadows;
} HaylenLighting2DLighting2DQuery;

// The id of the type of `HaylenLighting2DLighting2DQuery`, the hash of `haylen.lighting2d.Lighting2D.Query`.
static const uint64_t HAYLEN_LIGHTING2D_LIGHTING2D_QUERY_TYPE = 0xBCF767B059085766ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenLighting2DLighting2DTable`.
static const char HAYLEN_LIGHTING2D_LIGHTING2D_SERVICE[] = "haylen.lighting2d.Lighting2D";

// The light of the nodes of the 2D trees, for the rules of a game that ask how bright a place is, such as a guard that sees only what is lit or a plant that grows in the light.
typedef struct HaylenLighting2DLighting2DTable {
    // Returns the light that the ambient light and the `light2d` components of the nodes of a tree that show leave at a point of the world, in the order of the tree and without normal maps, as the lit canvas that draws the tree shows it.
    HaylenResult (*illuminate)(void* self, uint64_t tree, HaylenVec2 point, const HaylenLighting2DLighting2DQuery* query, HaylenColor* result, HaylenError* error);
} HaylenLighting2DLighting2DTable;

#ifdef __cplusplus
}
#endif
