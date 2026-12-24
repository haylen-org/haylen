// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `3bedda62525c8efb8fc1b09bfabb40da760d524b5069d5980a50447eeef440c3`.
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

// What a node of a behavior tree answers when it ticks.
enum HaylenAiBehaviorStatus { HAYLEN_AI_BEHAVIOR_STATUS_SUCCESS = 0, HAYLEN_AI_BEHAVIOR_STATUS_FAILURE = 1, HAYLEN_AI_BEHAVIOR_STATUS_RUNNING = 2 };

// One tick of one node of the kind, which stays valid for the call alone.
typedef struct HaylenAiBehaviorNodeStep {
    HaylenStruct header;
    uint64_t node;
    HaylenVariant options;
    varn_dataview* memory;
    uint32_t childCount;
    float deltaSeconds;
} HaylenAiBehaviorNodeStep;

// The id of the type of `HaylenAiBehaviorNodeStep`, the hash of `haylen.ai.BehaviorNode.Step`.
static const uint64_t HAYLEN_AI_BEHAVIOR_NODE_STEP_TYPE = 0x2377BCA4CEC012B0ULL;

// The numbers of a curve, which each shape reads as it needs.
typedef struct HaylenAiCurveShapeCurve {
    HaylenStruct header;
    float slope;
    float exponent;
    float shift;
    float offset;
} HaylenAiCurveShapeCurve;

// The id of the type of `HaylenAiCurveShapeCurve`, the hash of `haylen.ai.CurveShape.Curve`.
static const uint64_t HAYLEN_AI_CURVE_SHAPE_CURVE_TYPE = 0x3633DC0AE6F6B36BULL;

// The grid of a map, of at most 16777216 cells.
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
    double time;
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

// The description of a tree and the values that its blackboard starts with.
typedef struct HaylenAiBehaviorTreesOptions {
    HaylenStruct header;
    HaylenVariant description;
    HaylenVariant blackboard;
} HaylenAiBehaviorTreesOptions;

// The id of the type of `HaylenAiBehaviorTreesOptions`, the hash of `haylen.ai.BehaviorTrees.Options`.
static const uint64_t HAYLEN_AI_BEHAVIOR_TREES_OPTIONS_TYPE = 0x687B33953D8CC351ULL;

// How a machine starts.
typedef struct HaylenAiStateMachinesOptions {
    HaylenStruct header;
    HaylenString initial;
} HaylenAiStateMachinesOptions;

// The id of the type of `HaylenAiStateMachinesOptions`, the hash of `haylen.ai.StateMachines.Options`.
static const uint64_t HAYLEN_AI_STATE_MACHINES_OPTIONS_TYPE = 0x44D25B497D374A21ULL;

// How a selector chooses.
typedef struct HaylenAiUtilitySelectorsOptions {
    HaylenStruct header;
    float tolerance;
    uint64_t seed;
} HaylenAiUtilitySelectorsOptions;

// The id of the type of `HaylenAiUtilitySelectorsOptions`, the hash of `haylen.ai.UtilitySelectors.Options`.
static const uint64_t HAYLEN_AI_UTILITY_SELECTORS_OPTIONS_TYPE = 0x817DC5E70068857CULL;

// A consideration of an option, whose input runs from `minimum` to `maximum` before its curve.
typedef struct HaylenAiUtilitySelectorsConsideration {
    HaylenStruct header;
    HaylenString name;
    float minimum;
    float maximum;
    HaylenString shape;
    HaylenAiCurveShapeCurve curve;
} HaylenAiUtilitySelectorsConsideration;

// The id of the type of `HaylenAiUtilitySelectorsConsideration`, the hash of `haylen.ai.UtilitySelectors.Consideration`.
static const uint64_t HAYLEN_AI_UTILITY_SELECTORS_CONSIDERATION_TYPE = 0x36634E90F663B656ULL;

// The option that a selector chose.
typedef struct HaylenAiUtilitySelectorsChoice {
    HaylenStruct header;
    bool found;
    uint32_t option;
    float score;
} HaylenAiUtilitySelectorsChoice;

// The id of the type of `HaylenAiUtilitySelectorsChoice`, the hash of `haylen.ai.UtilitySelectors.Choice`.
static const uint64_t HAYLEN_AI_UTILITY_SELECTORS_CHOICE_TYPE = 0x873DA5F59DF007E1ULL;

// A kind of node of behavior trees that a plugin adds by name, such as an attack or a patrol, which the trees of every language name in their descriptions with options of their own. Each node of the kind in a tree keeps a block of memory that the tree holds, so the plugin keeps the progress of every node without objects of its own.
typedef struct HaylenAiBehaviorNodeTable {
    // Tells how many bytes of memory each node of the kind keeps in its tree.
    HaylenResult (*getMemorySize)(void* self, uint32_t* result, HaylenError* error);
    // Ticks one node of the kind.
    HaylenResult (*tick)(void* self, const HaylenAiBehaviorNodeStep* step, uint32_t* result, HaylenError* error);
} HaylenAiBehaviorNodeTable;

// A shape of response curves that a plugin adds by name, such as a curve of steps or of a table of points, which the considerations of utility selectors name next to the shapes of the engine. The selector clamps the input and the result to the range from 0 to 1.
typedef struct HaylenAiCurveShapeTable {
    // Turns an input into a utility.
    HaylenResult (*evaluate)(void* self, float input, const HaylenAiCurveShapeCurve* curve, float* result, HaylenError* error);
} HaylenAiCurveShapeTable;

// A state of a state machine of `haylen.ai.StateMachines`, which the machine enters, updates while it is the current state and exits.
typedef struct HaylenAiMachineStateTable {
    // Runs when the machine enters the state.
    HaylenResult (*enter)(void* self, HaylenError* error);
    // Runs at every update of the machine while the state is current.
    HaylenResult (*update)(void* self, float deltaSeconds, HaylenError* error);
    // Runs when the machine leaves the state.
    HaylenResult (*exit)(void* self, HaylenError* error);
} HaylenAiMachineStateTable;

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
    // Adds every cell of another map of the same size, multiplied by a weight, such as the danger of the enemies taken from the presence of the allies.
    HaylenResult (*addMap)(void* self, HaylenHandle map, HaylenHandle other, float weight, HaylenError* error);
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
    // Moves the positions that a perception remembers to an origin moved by the offset, so each one is smaller by it, as the world moves with the origin of a 3D node tree.
    HaylenResult (*shiftOrigin)(void* self, HaylenHandle perception, HaylenDVec3 offset, HaylenError* error);
} HaylenAiPerceptionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiBehaviorNodesTable`.
static const char HAYLEN_AI_BEHAVIOR_NODES_SERVICE[] = "haylen.ai.BehaviorNodes";

// The kinds of nodes of behavior trees that plugins add by name, which the descriptions of trees name as the kind of a node.
typedef struct HaylenAiBehaviorNodesTable {
    // Adds a kind of behavior node under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject entry, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind of behavior node, and a tree that still holds a node of the kind fails at its next tick with a sentence that names the kind.
    HaylenResult (*remove)(void* self, HaylenHandle entry, HaylenError* error);
    // Finds a kind of behavior node by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenAiBehaviorNodesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiCurveShapesTable`.
static const char HAYLEN_AI_CURVE_SHAPES_SERVICE[] = "haylen.ai.CurveShapes";

// The shapes of response curves that plugins add by name, which the considerations of utility selectors name as their shape.
typedef struct HaylenAiCurveShapesTable {
    // Adds a shape of response curves under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject entry, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a shape of response curves, and a selector that still scores with it fails at its next score with a sentence that names the shape.
    HaylenResult (*remove)(void* self, HaylenHandle entry, HaylenError* error);
    // Finds a shape of response curves by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenAiCurveShapesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiBehaviorTreesTable`.
static const char HAYLEN_AI_BEHAVIOR_TREES_SERVICE[] = "haylen.ai.BehaviorTrees";

// The behavior trees that plugins make from descriptions and tick by their handles, and the functions that a node of a plugin calls while it ticks to tick its children and to share the values of the blackboard of its tree.
typedef struct HaylenAiBehaviorTreesTable {
    // Makes a tree from a description, kept until it is released or the owner ends. A description is a map with the `kind` of the node, which names a composite, a decorator or `wait` of the engine or a kind of node of `haylen.ai.BehaviorNodes`, its `children` as a list of descriptions, its `count` and `seconds` where its kind takes them, and the `options` that a kind of a plugin reads.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAiBehaviorTreesOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a tree.
    HaylenResult (*release)(void* self, HaylenHandle tree, HaylenError* error);
    // Ticks the root of a tree, which returns to its first child after it finishes.
    HaylenResult (*tick)(void* self, HaylenHandle tree, float deltaSeconds, uint32_t* result, HaylenError* error);
    // Forgets the running children, counters, timers and the memory of the nodes of a tree, keeping its blackboard.
    HaylenResult (*reset)(void* self, HaylenHandle tree, HaylenError* error);
    // Reads a value of the blackboard of a tree.
    HaylenResult (*getValue)(void* self, HaylenHandle tree, HaylenString key, HaylenVariant* result, HaylenError* error);
    // Writes a value of the blackboard of a tree.
    HaylenResult (*setValue)(void* self, HaylenHandle tree, HaylenString key, HaylenVariant value, HaylenError* error);
    // Ticks a child of a node of a plugin while the node ticks.
    HaylenResult (*tickChild)(void* self, uint64_t node, uint32_t index, float deltaSeconds, uint32_t* result, HaylenError* error);
    // Forgets the progress of a child of a node of a plugin while the node ticks, such as a child that the node stops running.
    HaylenResult (*resetChild)(void* self, uint64_t node, uint32_t index, HaylenError* error);
    // Reads a value of the blackboard of the tree of a node of a plugin while the node ticks.
    HaylenResult (*getNodeValue)(void* self, uint64_t node, HaylenString key, HaylenVariant* result, HaylenError* error);
    // Writes a value of the blackboard of the tree of a node of a plugin while the node ticks.
    HaylenResult (*setNodeValue)(void* self, uint64_t node, HaylenString key, HaylenVariant value, HaylenError* error);
} HaylenAiBehaviorTreesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiStateMachinesTable`.
static const char HAYLEN_AI_STATE_MACHINES_SERVICE[] = "haylen.ai.StateMachines";

// The state machines that plugins make and drive by their handles, which run one named state at a time.
typedef struct HaylenAiStateMachinesTable {
    // Makes a machine without states, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAiStateMachinesOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a machine.
    HaylenResult (*release)(void* self, HaylenHandle machine, HaylenError* error);
    // Adds a state to a machine, which stays while the machine lives.
    HaylenResult (*addState)(void* self, HaylenHandle machine, HaylenString name, HaylenObject state, HaylenError* error);
    // Leaves the current state and enters the state of the name, after the change that runs, in the order of the requests.
    HaylenResult (*change)(void* self, HaylenHandle machine, HaylenString name, HaylenError* error);
    // Updates the current state of a machine.
    HaylenResult (*update)(void* self, HaylenHandle machine, float deltaSeconds, HaylenError* error);
    // Tells the current state of a machine, which is empty until its first change.
    HaylenResult (*getCurrent)(void* self, HaylenHandle machine, HaylenString* result, HaylenError* error);
    // Tells the state that a machine left last, which is empty until its second change.
    HaylenResult (*getPrevious)(void* self, HaylenHandle machine, HaylenString* result, HaylenError* error);
    // Tells the seconds that a machine spent in its current state.
    HaylenResult (*getElapsed)(void* self, HaylenHandle machine, double* result, HaylenError* error);
} HaylenAiStateMachinesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAiUtilitySelectorsTable`.
static const char HAYLEN_AI_UTILITY_SELECTORS_SERVICE[] = "haylen.ai.UtilitySelectors";

// The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations times its weight and choose the best one. Each consideration counts a little more than its own value the more considerations its option has, so an option does not fall behind for having many. The plugin sets the input of each consideration before it scores.
typedef struct HaylenAiUtilitySelectorsTable {
    // Makes a selector without options, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAiUtilitySelectorsOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a selector.
    HaylenResult (*release)(void* self, HaylenHandle selector, HaylenError* error);
    // Adds an option to a selector.
    HaylenResult (*addOption)(void* self, HaylenHandle selector, HaylenString name, float weight, uint32_t* result, HaylenError* error);
    // Adds a consideration to an option of a selector, whose input is 0 until the plugin sets it.
    HaylenResult (*addConsideration)(void* self, HaylenHandle selector, uint32_t option, const HaylenAiUtilitySelectorsConsideration* consideration, uint32_t* result, HaylenError* error);
    // Sets the input of a consideration, which the next score reads.
    HaylenResult (*setInput)(void* self, HaylenHandle selector, uint32_t option, uint32_t consideration, float value, HaylenError* error);
    // Scores an option by its considerations and its weight.
    HaylenResult (*score)(void* self, HaylenHandle selector, uint32_t option, float* result, HaylenError* error);
    // Chooses an option by the tolerance of the selector, where earlier options win ties of the best score.
    HaylenResult (*choose)(void* self, HaylenHandle selector, HaylenAiUtilitySelectorsChoice* result, HaylenError* error);
} HaylenAiUtilitySelectorsTable;

#ifdef __cplusplus
}
#endif
