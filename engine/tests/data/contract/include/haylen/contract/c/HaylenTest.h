// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `2acf4ee15cb6319304004d8d4544cfd4c86411ee97369f85e68ebe02ef018ed9`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// A context of the tests of the engine, which proves the events that a description generates, the registries that take the objects of an interface that plugins implement and the release of what a refused call hands over.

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

// What the callbacks of a commission receive.
typedef struct HaylenTestCommissionsFinished {
    HaylenStruct header;
    uint32_t strokes;
} HaylenTestCommissionsFinished;

// The id of the type of `HaylenTestCommissionsFinished`, the hash of `haylen.test.Commissions.Finished`.
static const uint64_t HAYLEN_TEST_COMMISSIONS_FINISHED_TYPE = 0x247D0CC3EB4FA70AULL;

// What to paint.
typedef struct HaylenTestCommissionsOrder {
    HaylenStruct header;
    uint32_t strokes;
    HaylenCallback progressed;
} HaylenTestCommissionsOrder;

// The id of the type of `HaylenTestCommissionsOrder`, the hash of `haylen.test.Commissions.Order`.
static const uint64_t HAYLEN_TEST_COMMISSIONS_ORDER_TYPE = 0x37DBB06CBB4C1654ULL;

// Paints strokes for the registry of painters, which a plugin implements and adds under an owner.
typedef struct HaylenTestPainterTable {
    // Paints strokes.
    HaylenResult (*paint)(void* self, uint32_t strokes, uint32_t* result, HaylenError* error);
} HaylenTestPainterTable;

// What a commission is painted on, which the call that takes it hands over.
typedef struct HaylenTestCanvasTable {
    // Lets go of the canvas.
    void (*release)(void* self);
} HaylenTestCanvasTable;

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

// The qualified name by which plugins provide and require the service whose table is `HaylenTestCommissionsTable`.
static const char HAYLEN_TEST_COMMISSIONS_SERVICE[] = "haylen.test.Commissions";

// Takes commissions of paintings, whose calls hand over a canvas and callbacks, one of them inside a struct.
typedef struct HaylenTestCommissionsTable {
    // Commissions a painting from a painter.
    HaylenResult (*commission)(void* self, HaylenObject painter, HaylenObject canvas, const HaylenTestCommissionsOrder* order, HaylenCallback finished, HaylenError* error);
} HaylenTestCommissionsTable;

#ifdef __cplusplus
}
#endif
