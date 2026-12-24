// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `e1654e2ed4098b351b08a72456490ab908233a97bf8997cd32edb0869a12f008`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The generators of 3D content of the engine, which the built-in plugin `haylen.procedural3d` provides: the booleans that join, cut and intersect closed meshes, which plugins add.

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

#ifdef __cplusplus
}
#endif
