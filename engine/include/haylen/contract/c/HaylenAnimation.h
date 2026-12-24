// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `1d7681c90ee9d5d84a699c44350a1b3c9488c33f4b439a0ff031c9f1d6c772bc`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The animation that both dimensions share, which the built-in plugin `haylen.animation` provides, with the tracks and the blend nodes that plugins add by name: a track carries a value of the plugin in the clips of characters, such as a parameter of a material, and a blend node sets the weights of the layers of an animator from a parameter that the app moves, such as the speed and the direction of a walk, and with the state graphs that pick what a character plays.

// What a clip or a sprite animation does at its ends, in 2D and in 3D alike.
enum HaylenAnimationLoop { HAYLEN_ANIMATION_LOOP_LOOP = 0, HAYLEN_ANIMATION_LOOP_ONCE = 1, HAYLEN_ANIMATION_LOOP_PING_PONG = 2 };

// How the values of a track come between two keys, in 2D and in 3D alike: the value of the key before, a straight line, a cubic Hermite spline or a cubic Bezier curve.
enum HaylenAnimationInterpolation { HAYLEN_ANIMATION_INTERPOLATION_STEP = 0, HAYLEN_ANIMATION_INTERPOLATION_LINEAR = 1, HAYLEN_ANIMATION_INTERPOLATION_CUBIC_SPLINE = 2, HAYLEN_ANIMATION_INTERPOLATION_BEZIER = 3 };

// How a layer of an animator puts its clip over the layers under it, in 2D and in 3D alike.
enum HaylenAnimationLayerMode { HAYLEN_ANIMATION_LAYER_MODE_OVERRIDE = 0, HAYLEN_ANIMATION_LAYER_MODE_ADDITIVE = 1 };

// What an animator reports, in 2D and in 3D alike.
enum HaylenAnimationAnimatorEvent { HAYLEN_ANIMATION_ANIMATOR_EVENT_EVENT = 0, HAYLEN_ANIMATION_ANIMATOR_EVENT_COMPLETE = 1 };

// The share of a bone in a mask.
typedef struct HaylenAnimationBoneWeight {
    HaylenStruct header;
    HaylenString bone;
    float weight;
} HaylenAnimationBoneWeight;

// The id of the type of `HaylenAnimationBoneWeight`, the hash of `haylen.animation.BoneWeight`.
static const uint64_t HAYLEN_ANIMATION_BONE_WEIGHT_TYPE = 0xB67039D377F1AF9CULL;

// A layer over the clip of an animator, in 2D and in 3D alike.
typedef struct HaylenAnimationAnimatorLayer {
    HaylenStruct header;
    HaylenString clip;
    uint32_t mode;
    float weight;
    const HaylenAnimationBoneWeight* mask;
    size_t maskCount;
    uint32_t loop;
    float speed;
    bool sync;
    bool holding;
} HaylenAnimationAnimatorLayer;

// The id of the type of `HaylenAnimationAnimatorLayer`, the hash of `haylen.animation.AnimatorLayer`.
static const uint64_t HAYLEN_ANIMATION_ANIMATOR_LAYER_TYPE = 0xB0B7C28E66DFFA34ULL;

// What a listener of an animator hears.
typedef struct HaylenAnimationAnimatorMoment {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
    uint32_t event;
    HaylenString name;
    float time;
    HaylenVariant data;
} HaylenAnimationAnimatorMoment;

// The id of the type of `HaylenAnimationAnimatorMoment`, the hash of `haylen.animation.AnimatorMoment`.
static const uint64_t HAYLEN_ANIMATION_ANIMATOR_MOMENT_TYPE = 0xB362333E520B921BULL;

// The value of one target of the track that an animator reached in an update, which stays valid for the call alone.
typedef struct HaylenAnimationTrackSample {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
    HaylenString target;
    HaylenVec4 value;
} HaylenAnimationTrackSample;

// The id of the type of `HaylenAnimationTrackSample`, the hash of `haylen.animation.Track.Sample`.
static const uint64_t HAYLEN_ANIMATION_TRACK_SAMPLE_TYPE = 0x5175F64380D72477ULL;

// The layers of one animator in one update, with the view of their weights that the blend node writes, which stays valid for the call alone.
typedef struct HaylenAnimationBlendNodeStep {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
    HaylenVec2 parameter;
    float deltaSeconds;
    uint32_t count;
    varn_dataview* weights;
} HaylenAnimationBlendNodeStep;

// The id of the type of `HaylenAnimationBlendNodeStep`, the hash of `haylen.animation.BlendNode.Step`.
static const uint64_t HAYLEN_ANIMATION_BLEND_NODE_STEP_TYPE = 0x905C4658AC01B67FULL;

// What a parameter holds.
enum HaylenAnimationStateGraphsKind { HAYLEN_ANIMATION_STATE_GRAPHS_KIND_NUMBER = 0, HAYLEN_ANIMATION_STATE_GRAPHS_KIND_BOOLEAN = 1, HAYLEN_ANIMATION_STATE_GRAPHS_KIND_TRIGGER = 2, HAYLEN_ANIMATION_STATE_GRAPHS_KIND_VECTOR = 3 };

// What a graph is made of.
typedef struct HaylenAnimationStateGraphsOptions {
    HaylenStruct header;
    HaylenString document;
} HaylenAnimationStateGraphsOptions;

// The id of the type of `HaylenAnimationStateGraphsOptions`, the hash of `haylen.animation.StateGraphs.Options`.
static const uint64_t HAYLEN_ANIMATION_STATE_GRAPHS_OPTIONS_TYPE = 0x04A1B939A18D2BA2ULL;

// A state of a graph.
typedef struct HaylenAnimationStateGraphsState {
    HaylenStruct header;
    HaylenString name;
} HaylenAnimationStateGraphsState;

// The id of the type of `HaylenAnimationStateGraphsState`, the hash of `haylen.animation.StateGraphs.State`.
static const uint64_t HAYLEN_ANIMATION_STATE_GRAPHS_STATE_TYPE = 0x413B4D2115F0FEC1ULL;

// A parameter of a graph.
typedef struct HaylenAnimationStateGraphsParameter {
    HaylenStruct header;
    HaylenString name;
    uint32_t kind;
} HaylenAnimationStateGraphsParameter;

// The id of the type of `HaylenAnimationStateGraphsParameter`, the hash of `haylen.animation.StateGraphs.Parameter`.
static const uint64_t HAYLEN_ANIMATION_STATE_GRAPHS_PARAMETER_TYPE = 0x519BCB57901DDA83ULL;

// What a player reports.
enum HaylenAnimationStateGraphPlayersEvent { HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_EVENT_STATE_CHANGED = 0, HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_EVENT_UPDATE = 1 };

// Where a player stands.
typedef struct HaylenAnimationStateGraphPlayersState {
    HaylenStruct header;
    HaylenString state;
    float stateTime;
    HaylenString clip;
    bool traveling;
} HaylenAnimationStateGraphPlayersState;

// The id of the type of `HaylenAnimationStateGraphPlayersState`, the hash of `haylen.animation.StateGraphPlayers.State`.
static const uint64_t HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_STATE_TYPE = 0xAD7D3D89E43E1A7EULL;

// What a listener of a player hears.
typedef struct HaylenAnimationStateGraphPlayersMoment {
    HaylenStruct header;
    uint32_t event;
    HaylenString from;
    HaylenString to;
    float deltaSeconds;
} HaylenAnimationStateGraphPlayersMoment;

// The id of the type of `HaylenAnimationStateGraphPlayersMoment`, the hash of `haylen.animation.StateGraphPlayers.Moment`.
static const uint64_t HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_MOMENT_TYPE = 0x1A3A30F290A6E215ULL;

// A track that a plugin adds by name, whose keys the clips of characters carry for the targets that the plugin reads, such as the glow of an aura or the volume of a sound. An animator hands the track the value of each of its targets once in every update, mixed from its clips, its layers and its crossfades and blended toward the rest of the target where they leave it unkeyed, as the engine mixes the bones toward their bind pose.
typedef struct HaylenAnimationTrackTable {
    // Applies the value of a target of the track for one update of an animator.
    HaylenResult (*apply)(void* self, const HaylenAnimationTrackSample* sample, HaylenError* error);
    // Returns the rest of a target for an animator, the value that the target had before any clip moved it, such as the color that a material has of its own, which the animator blends toward where its clips leave the target unkeyed and applies once no clip keys it. An animator asks it once, when a clip that keys the target starts to play.
    HaylenResult (*getRest)(void* self, uint64_t tree, uint64_t node, HaylenString target, HaylenVec4* result, HaylenError* error);
} HaylenAnimationTrackTable;

// A blend node that a plugin adds by name, which an animator asks in every update for the weights of the layers that it blends, from the parameter that the app moves, such as a blend of walking and running by the speed of a character.
typedef struct HaylenAnimationBlendNodeTable {
    // Sets the weights of the layers of an animator for one update.
    HaylenResult (*evaluate)(void* self, const HaylenAnimationBlendNodeStep* step, HaylenError* error);
} HaylenAnimationBlendNodeTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimationTracksTable`.
static const char HAYLEN_ANIMATION_TRACKS_SERVICE[] = "haylen.animation.Tracks";

// The tracks that plugins add by name, which the clips of characters key under the name of the track.
typedef struct HaylenAnimationTracksTable {
    // Adds a track under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject track, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a track, and an animator that still plays it fails at its next update with a sentence that names the track.
    HaylenResult (*remove)(void* self, HaylenHandle track, HaylenError* error);
    // Finds a track by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenAnimationTracksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimationBlendNodesTable`.
static const char HAYLEN_ANIMATION_BLEND_NODES_SERVICE[] = "haylen.animation.BlendNodes";

// The blend nodes that plugins add by name, which animators name with the layers that they blend.
typedef struct HaylenAnimationBlendNodesTable {
    // Adds a blend node under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject node, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a blend node, and an animator that still blends with it fails at its next update with a sentence that names the blend node.
    HaylenResult (*remove)(void* self, HaylenHandle node, HaylenError* error);
    // Finds a blend node by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenAnimationBlendNodesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimationStateGraphsTable`.
static const char HAYLEN_ANIMATION_STATE_GRAPHS_SERVICE[] = "haylen.animation.StateGraphs";

// The state graphs that plugins make while the app runs, such as those of a kit of characters or of an editor, and those of the files that the app loads. A graph holds the states of a character, the clip or the blend tree that each one plays and the transitions between them, checked once, and any number of players of both dimensions share it. It lives until it is released or its owner ends, and for as long as a player or a script holds it.
typedef struct HaylenAnimationStateGraphsTable {
    // Makes a graph. Fails with `invalid` for a text that is no JSON and for a state, a transition, a condition or a parameter that the graph cannot hold, with the sentence that names it.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimationStateGraphsOptions* options, HaylenHandle* result, HaylenError* error);
    // Hands over the states of a graph in the order of the description, those of a machine after one another.
    HaylenResult (*getStates)(void* self, HaylenHandle graph, HaylenSink states, HaylenError* error);
    // Hands over the parameters of a graph.
    HaylenResult (*getParameters)(void* self, HaylenHandle graph, HaylenSink parameters, HaylenError* error);
    // Returns a graph as an object of the registered type `StateGraph`, which an event, a result of a method or a value of a module hands to scripts, where it is the `StateGraph` of `haylen.animation`. An asset type of a plugin whose `value` is `StateGraph` hands it out too. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle graph, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a graph that a script, C++ or `haylen.assets.Assets` handed over as an object of the registered type `StateGraph`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a graph go, which its players keep for as long as they play it.
    HaylenResult (*release)(void* self, HaylenHandle graph, HaylenError* error);
} HaylenAnimationStateGraphsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimationStateGraphPlayersTable`.
static const char HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_SERVICE[] = "haylen.animation.StateGraphPlayers";

// The players of state graphs, each of which keeps the values of the parameters and the state of one character and switches the clips of what it plays on. The function `makeStateGraphPlayer` of `haylen.animation2d.Animators2D` and of `haylen.animation3d.Animators3D` makes a player on the animator of a node, that of `haylen.animation2d.SpriteAnimators2D` one on a sprite animator, and a player that a script made joins with `fromInstance`. A player moves only when `update` moves it, once in each update of the game and before its animator, and it never advances the clips, which the animator does. It lives until it is released or its owner ends, and for as long as a script holds it.
typedef struct HaylenAnimationStateGraphPlayersTable {
    // Sets a parameter: a number, a boolean, a vector of two numbers, or `true` for a trigger, which stays set until a transition takes it. Fails with `invalid` for a parameter that the graph lacks and for a value of another kind or one that is not finite.
    HaylenResult (*setParameter)(void* self, HaylenHandle player, HaylenString name, HaylenVariant value, HaylenError* error);
    // Returns the value of a parameter, which is `false` for a trigger. Fails with `invalid` for a parameter that the graph lacks.
    HaylenResult (*getParameter)(void* self, HaylenHandle player, HaylenString name, HaylenVariant* result, HaylenError* error);
    // Fires a trigger, which stays set until a transition takes it. Fails with `invalid` for a parameter that the graph lacks or that is no trigger.
    HaylenResult (*trigger)(void* self, HaylenHandle player, HaylenString name, HaylenError* error);
    // Takes at most one transition, whose condition holds or that a way leads through, turns a blend space to its vector and blends the clips of a tree. Fails with `failed` for a listener that fails and for an animator whose node is gone.
    HaylenResult (*update)(void* self, HaylenHandle player, float deltaSeconds, HaylenError* error);
    // Enters a state at once, from its start, whatever the transitions say. Fails with `invalid` for a state that the graph lacks.
    HaylenResult (*enter)(void* self, HaylenHandle player, HaylenString state, HaylenError* error);
    // Moves toward a state along the fewest transitions, one in each update once the exit time of its state passed, whatever their conditions say. Fails with `invalid` for a state that the graph lacks or that no transitions lead to.
    HaylenResult (*travel)(void* self, HaylenHandle player, HaylenString state, HaylenError* error);
    // Returns where a player stands, whose texts are valid until the player moves.
    HaylenResult (*getState)(void* self, HaylenHandle player, HaylenAnimationStateGraphPlayersState* result, HaylenError* error);
    // Calls a listener on every event of a kind of a player, inside the call that moves it, until the player is gone or the owner ends. An error of the listener reaches the caller that moves the player.
    HaylenResult (*listen)(void* self, HaylenHandle player, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Returns a player as an object of the registered type `StateGraphPlayer`, which an event, a result of a method or a value of a module hands to scripts, where it is the `StateGraphPlayer` of `haylen.animation`. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle player, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a player that a script or C++ handed over as an object of the registered type `StateGraphPlayer`, which both sides then share, such as the player of a character whose parameters a plugin sets. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a player go, whose animator goes on with the clip that it plays.
    HaylenResult (*release)(void* self, HaylenHandle player, HaylenError* error);
} HaylenAnimationStateGraphPlayersTable;

#ifdef __cplusplus
}
#endif
