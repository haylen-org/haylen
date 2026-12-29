// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `fb100aec1772cefc455279125d8f731e95076711684f2a7d164cf9fd4add3324`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// A context of the tests of the engine, which proves the events that a description generates, the registries that take the objects of an interface that plugins implement and the release of what a refused call hands over.

// How paint shines once it is dry.
enum HaylenTestPainterFinish { HAYLEN_TEST_PAINTER_FINISH_MATTE = 0, HAYLEN_TEST_PAINTER_FINISH_GLOSS = 1 };

// A stroke of a painter.
typedef struct HaylenTestPainterStroke {
    HaylenStruct header;
    float width;
} HaylenTestPainterStroke;

// The id of the type of `HaylenTestPainterStroke`, the hash of `haylen.test.Painter.Stroke`.
static const uint64_t HAYLEN_TEST_PAINTER_STROKE_TYPE = 0x62190F425273AF7BULL;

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
    // Draws the outline of the strokes.
    // The pointer may be null. A call then does nothing.
    void (*drawOutline)(void* self);
    // Fills the area of the strokes.
    // The pointer may be null. A call then does nothing.
    void (*fillArea)(void* self);
    // Tells whether the paint is still wet.
    // The pointer may be null. The registry paints the next round at once.
    bool (*isWet)(void* self);
    // Returns how much the painter thins its paint.
    // The pointer may be null. The strokes keep their whole color.
    float (*getThinning)(void* self);
    // Returns how the paint shines once it is dry.
    // The pointer may be null. The strokes shine.
    uint32_t (*getFinish)(void* self);
    // Writes the state of the painter.
    // The pointer may be null. A call then does nothing.
    void (*save)(void* self, HaylenSink strokes);
    // Takes the painter back to a state that `save` wrote.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*restore)(void* self, uint32_t strokes, HaylenError* error);
    // Dries the paint and answers once with the last stroke.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The painter dries no paint."
    HaylenResult (*dry)(void* self, HaylenCallback done, HaylenError* error);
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
    // Tells whether the painter takes commissions now.
    // The pointer may be null. The painter takes every commission.
    bool (*isOpen)(void* self);
    // Names the price of a painting.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The painter names no price."
    HaylenResult (*getPrice)(void* self, uint32_t strokes, HaylenVariant* result, HaylenError* error);
    // Cancels the commissions that wait.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*cancel)(void* self, HaylenCallback cancelled, HaylenError* error);
} HaylenTestCommissionsTable;

#ifdef __cplusplus
}
#endif
