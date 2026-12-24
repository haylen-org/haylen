// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `337239fa3c00ed87302608e009093795e5b64c1170672dc2c208daf6b900fbcf`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The animation that both dimensions share, which the built-in plugin `haylen.animation` provides, with the tracks and the blend nodes that plugins add by name: a track carries a value of the plugin in the clips of characters, such as a parameter of a material, and a blend node sets the weights of the layers of an animator from a parameter that the app moves, such as the speed and the direction of a walk.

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

#ifdef __cplusplus
}
#endif
