// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `7a8e9c9cc471726d417c911aa0e391f038809732b6ac0929c65482c16d7e15e6`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// A context of the tests of the engine, which proves the events that a description generates and the registries that take the objects of an interface that plugins implement.

// The most strokes that a painter painted.
typedef struct HaylenTestPaintersRecord {
    HaylenStruct header;
    HaylenObject painter;
    uint32_t strokes;
} HaylenTestPaintersRecord;

// The id of the type of `HaylenTestPaintersRecord`, the hash of `haylen.test.Painters.Record`.
static const uint64_t HAYLEN_TEST_PAINTERS_RECORD_TYPE = 0x3AE72033B640381BULL;

// The painters painted, which every listener of the type hears.
typedef struct HaylenTestPaintersPainted {
    HaylenStruct header;
    int64_t strokes;
    uint32_t painters;
    HaylenString label;
    double ratio;
    bool complete;
    HaylenVec2 position;
    HaylenColor tint;
} HaylenTestPaintersPainted;

// The id of the type of `HaylenTestPaintersPainted`, the hash of `haylen.test.Painters.Painted`.
static const uint64_t HAYLEN_TEST_PAINTERS_PAINTED_TYPE = 0x2D6A66F154D53733ULL;

// The name of the type of `HaylenTestPaintersPainted` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_TEST_PAINTERS_PAINTED_NAME[] = "Painted";

// Paints strokes for the registry of painters, which a plugin implements and adds under an owner.
typedef struct HaylenTestPainterTable {
    // Paints strokes.
    HaylenResult (*paint)(void* self, uint32_t strokes, uint32_t* result, HaylenError* error);
} HaylenTestPainterTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTestPaintersTable`.
static const char HAYLEN_TEST_PAINTERS_SERVICE[] = "haylen.test.Painters";

// The registry of painters, which asks every painter to paint and publishes how much they painted.
typedef struct HaylenTestPaintersTable {
    // Returns the most strokes that a painter painted in one round.
    HaylenResult (*getRecord)(void* self, HaylenTestPaintersRecord* result, HaylenError* error);
    // Adds a painter under an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject painter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a painter.
    HaylenResult (*remove)(void* self, HaylenHandle painter, HaylenError* error);
    // Asks every painter to paint and publishes the event `Painted`.
    HaylenResult (*paintAll)(void* self, uint32_t strokes, HaylenString label, uint32_t* result, HaylenError* error);
} HaylenTestPaintersTable;

#ifdef __cplusplus
}
#endif
