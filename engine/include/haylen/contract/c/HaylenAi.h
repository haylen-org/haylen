// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `8379ef9ef11a2d73b03dd79b16fc184d7d7a54d0d638447e33bfe0116b43b44d`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The decisions of the agents of an app, which the built-in plugin `haylen.ai` provides: influence maps that agents read to choose where to go, and perceptions that remember what the senses of an agent found, which plugins of every language make and drive by their handles, such as a sense of a plugin that reports what an agent hears.

// How a stamp of an influence map weakens from its center to its radius.
enum HaylenAiFalloff { HAYLEN_AI_FALLOFF_CONSTANT = 0, HAYLEN_AI_FALLOFF_LINEAR = 1, HAYLEN_AI_FALLOFF_QUADRATIC = 2 };

// The sense that perceived a target.
enum HaylenAiSense { HAYLEN_AI_SENSE_SIGHT = 0, HAYLEN_AI_SENSE_HEARING = 1, HAYLEN_AI_SENSE_TOUCH = 2 };

// What changed for a target of a perception.
enum HaylenAiPerceptionChange { HAYLEN_AI_PERCEPTION_CHANGE_PERCEIVED = 0, HAYLEN_AI_PERCEPTION_CHANGE_LOST = 1, HAYLEN_AI_PERCEPTION_CHANGE_FORGOTTEN = 2 };

// The grid of a map.
typedef struct HaylenAiInfluenceMapsOptions {
    HaylenStruct header;
    int32_t columns;
    int32_t rows;
    float cellSize;
    HaylenVec2 origin;
} HaylenAiInfluenceMapsOptions;

// The id of the type of `HaylenAiInfluenceMapsOptions`, the hash of `haylen.ai.InfluenceMaps.Options`.
static const uint64_t HAYLEN_AI_INFLUENCE_MAPS_OPTIONS_TYPE = 0xF5F8110AD3E7E5CEULL;

// The value of a cell at its center.
typedef struct HaylenAiInfluenceMapsSpot {
    HaylenStruct header;
    bool found;
    HaylenVec2 position;
    float value;
} HaylenAiInfluenceMapsSpot;

// The id of the type of `HaylenAiInfluenceMapsSpot`, the hash of `haylen.ai.InfluenceMaps.Spot`.
static const uint64_t HAYLEN_AI_INFLUENCE_MAPS_SPOT_TYPE = 0x1A6D81122C421DC8ULL;

// How a perception remembers.
typedef struct HaylenAiPerceptionsOptions {
    HaylenStruct header;
    float forgetAfter;
    uint32_t maxRecords;
} HaylenAiPerceptionsOptions;

// The id of the type of `HaylenAiPerceptionsOptions`, the hash of `haylen.ai.Perceptions.Options`.
static const uint64_t HAYLEN_AI_PERCEPTIONS_OPTIONS_TYPE = 0xCA207E253AC79CA2ULL;

// What a sense found.
typedef struct HaylenAiPerceptionsStimulus {
    HaylenStruct header;
    uint64_t target;
    uint32_t sense;
    uint64_t team;
    HaylenVec3 position;
    float strength;
} HaylenAiPerceptionsStimulus;

// The id of the type of `HaylenAiPerceptionsStimulus`, the hash of `haylen.ai.Perceptions.Stimulus`.
static const uint64_t HAYLEN_AI_PERCEPTIONS_STIMULUS_TYPE = 0xC6F94109809D09F4ULL;

// What a perception knows of a target.
typedef struct HaylenAiPerceptionsRecord {
    HaylenStruct header;
    uint64_t target;
    uint32_t sense;
    uint64_t team;
    HaylenVec3 position;
    float strength;
    float time;
    bool sensed;
} HaylenAiPerceptionsRecord;

// The id of the type of `HaylenAiPerceptionsRecord`, the hash of `haylen.ai.Perceptions.Record`.
static const uint64_t HAYLEN_AI_PERCEPTIONS_RECORD_TYPE = 0x999FAAA51BA9C899ULL;

// A change of a target in the last update, with its record as it was.
typedef struct HaylenAiPerceptionsEvent {
    HaylenStruct header;
    uint32_t change;
    HaylenAiPerceptionsRecord record;
} HaylenAiPerceptionsEvent;

// The id of the type of `HaylenAiPerceptionsEvent`, the hash of `haylen.ai.Perceptions.Event`.
static const uint64_t HAYLEN_AI_PERCEPTIONS_EVENT_TYPE = 0x8297A1D63CB44634ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiInfluenceMapsTable`.
static const char HAYLEN_AI_INFLUENCE_MAPS_SERVICE[] = "haylen.ai.InfluenceMaps";

// The influence maps of plugins, grids of influence over the world, such as the threat of enemies or the pull of resources, each kept until it is released or its owner ends. The cell of the column `c` and the row `r` covers the square from `origin + (c, r) * cellSize`.
typedef struct HaylenAiInfluenceMapsTable {
    // Makes a map whose cells hold 0, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAiInfluenceMapsOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a map.
    HaylenResult (*release)(void* self, HaylenHandle map, HaylenError* error);
    // Returns the value of a cell.
    HaylenResult (*getCell)(void* self, HaylenHandle map, int32_t column, int32_t row, float* result, HaylenError* error);
    // Changes the value of a cell.
    HaylenResult (*setCell)(void* self, HaylenHandle map, int32_t column, int32_t row, float value, HaylenError* error);
    // Returns the value at a position of the world, interpolated between the centers of the cells, and 0 outside the map.
    HaylenResult (*sample)(void* self, HaylenHandle map, HaylenVec2 position, float* result, HaylenError* error);
    // Adds a strength to the cells whose centers lie within a radius of a point, weakened by the distance.
    HaylenResult (*stamp)(void* self, HaylenHandle map, HaylenVec2 center, float strength, float radius, uint32_t falloff, HaylenError* error);
    // Spreads the influence once: every cell moves toward the strongest influence of its eight neighbors, reduced by `e ^ (-decay * distance in cells)`.
    HaylenResult (*propagate)(void* self, HaylenHandle map, float decay, float momentum, HaylenError* error);
    // Multiplies every cell by a factor, such as a fade of old influence every frame.
    HaylenResult (*scale)(void* self, HaylenHandle map, float factor, HaylenError* error);
    // Gives every cell one value.
    HaylenResult (*fill)(void* self, HaylenHandle map, float value, HaylenError* error);
    // Returns the cell of the highest value whose center lies within a radius of a point.
    HaylenResult (*findHighest)(void* self, HaylenHandle map, HaylenVec2 center, float radius, HaylenAiInfluenceMapsSpot* result, HaylenError* error);
    // Returns the cell of the lowest value whose center lies within a radius of a point.
    HaylenResult (*findLowest)(void* self, HaylenHandle map, HaylenVec2 center, float radius, HaylenAiInfluenceMapsSpot* result, HaylenError* error);
} HaylenAiInfluenceMapsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiPerceptionsTable`.
static const char HAYLEN_AI_PERCEPTIONS_SERVICE[] = "haylen.ai.Perceptions";

// The perceptions of the agents of plugins, each kept until it is released or its owner ends. Each one remembers a record for each target that its senses perceived and forgets a target once it goes unsensed for `forgetAfter` seconds, and each update turns what happened since the update before into events in a fixed order.
typedef struct HaylenAiPerceptionsTable {
    // Makes a perception that knows no target, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAiPerceptionsOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a perception.
    HaylenResult (*release)(void* self, HaylenHandle perception, HaylenError* error);
    // Hands a perception a stimulus at its time, which the next update turns into events.
    HaylenResult (*report)(void* self, HaylenHandle perception, const HaylenAiPerceptionsStimulus* stimulus, HaylenError* error);
    // Advances the clock of a perception, loses the targets that sight did not see since the update before, forgets the records sensed too long ago and writes the events of the changes in the order they happened.
    HaylenResult (*update)(void* self, HaylenHandle perception, float seconds, HaylenSink events, HaylenError* error);
    // Writes the records of the targets that a perception knows, in the order they were first perceived.
    HaylenResult (*getRecords)(void* self, HaylenHandle perception, HaylenSink records, HaylenError* error);
    // Forgets a target at once, which the next update reports, and returns whether the perception knew it.
    HaylenResult (*forget)(void* self, HaylenHandle perception, uint64_t target, bool* result, HaylenError* error);
} HaylenAiPerceptionsTable;

#ifdef __cplusplus
}
#endif
