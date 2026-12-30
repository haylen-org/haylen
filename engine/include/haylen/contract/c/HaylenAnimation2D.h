// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `b7042a282ed5d6d4187e20b031c23eac08d54313852678dfbc3294479d08b4af`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenCore.h"

#ifdef __cplusplus
extern "C" {
#endif

// The animation of 2D, which the built-in plugin `haylen.animation2d` provides: the kinds of skeleton modifiers that plugins add by name, each of which moves the bones of the characters after their clips, such as a cape that swings, a tail that follows or the poses of a motion capture, the animators of the 2D nodes with their layers, their modifiers, their poses and their events, the skeletons and the sprite atlases that plugins make while the app runs, and the sprite animators, whose frames show in the sprites of the built-in plugin `haylen.graphics2d`, which provides them.

// A place, a turn and a scale, such as those of a bone in the space of its parent, where y grows downward.
typedef struct HaylenAnimation2DSkeleton2DTransform {
    HaylenStruct header;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 scale;
} HaylenAnimation2DSkeleton2DTransform;

// The id of the type of `HaylenAnimation2DSkeleton2DTransform`, the hash of `haylen.animation2d.Skeleton2D.Transform`.
static const uint64_t HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE = 0x5519142EB97C12BBULL;

// A bone of a skeleton.
typedef struct HaylenAnimation2DSkeleton2DBone {
    HaylenStruct header;
    HaylenString name;
    bool hasParent;
    uint64_t parent;
    HaylenAnimation2DSkeleton2DTransform rest;
    float length;
} HaylenAnimation2DSkeleton2DBone;

// The id of the type of `HaylenAnimation2DSkeleton2DBone`, the hash of `haylen.animation2d.Skeleton2D.Bone`.
static const uint64_t HAYLEN_ANIMATION2D_SKELETON2D_BONE_TYPE = 0x0FAC032C201655CFULL;

// What an app asks of a new modifier.
typedef struct HaylenAnimation2DSkeletonModifier2DOptions {
    HaylenStruct header;
    HaylenVariant description;
} HaylenAnimation2DSkeletonModifier2DOptions;

// The id of the type of `HaylenAnimation2DSkeletonModifier2DOptions`, the hash of `haylen.animation2d.SkeletonModifier2D.Options`.
static const uint64_t HAYLEN_ANIMATION2D_SKELETON_MODIFIER2D_OPTIONS_TYPE = 0x019A3ED24D826CDCULL;

// A run of the values that a modifier keeps between updates.
typedef struct HaylenAnimation2DSkeletonModifier2DValues {
    HaylenStruct header;
    const float* values;
    size_t valuesCount;
} HaylenAnimation2DSkeletonModifier2DValues;

// The id of the type of `HaylenAnimation2DSkeletonModifier2DValues`, the hash of `haylen.animation2d.SkeletonModifier2D.Values`.
static const uint64_t HAYLEN_ANIMATION2D_SKELETON_MODIFIER2D_VALUES_TYPE = 0x0A61A3FF56313D58ULL;

// The space of the transforms that a read of a pose gives.
enum HaylenAnimation2DAnimators2DPoseSpace { HAYLEN_ANIMATION2D_ANIMATORS2D_POSE_SPACE_LOCAL = 0, HAYLEN_ANIMATION2D_ANIMATORS2D_POSE_SPACE_MODEL = 1 };

// How an animator takes a skeleton modifier.
typedef struct HaylenAnimation2DAnimators2DModifierOptions {
    HaylenStruct header;
    float weight;
    uint64_t targetNode;
    HaylenAnimation2DSkeleton2DTransform target;
} HaylenAnimation2DAnimators2DModifierOptions;

// The id of the type of `HaylenAnimation2DAnimators2DModifierOptions`, the hash of `haylen.animation2d.Animators2D.ModifierOptions`.
static const uint64_t HAYLEN_ANIMATION2D_ANIMATORS2D_MODIFIER_OPTIONS_TYPE = 0x710F18B5D7600917ULL;

// What a skeleton is made of.
typedef struct HaylenAnimation2DSkeletons2DOptions {
    HaylenStruct header;
    HaylenString document;
    HaylenHandle atlas;
} HaylenAnimation2DSkeletons2DOptions;

// The id of the type of `HaylenAnimation2DSkeletons2DOptions`, the hash of `haylen.animation2d.Skeletons2D.Options`.
static const uint64_t HAYLEN_ANIMATION2D_SKELETONS2D_OPTIONS_TYPE = 0xBD1FCCC3C457F44AULL;

// A named area of a frame, such as a hitbox.
typedef struct HaylenAnimation2DSpriteAtlases2DBox {
    HaylenStruct header;
    HaylenString name;
    HaylenRect area;
} HaylenAnimation2DSpriteAtlases2DBox;

// The id of the type of `HaylenAnimation2DSpriteAtlases2DBox`, the hash of `haylen.animation2d.SpriteAtlases2D.Box`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_BOX_TYPE = 0xC4BE11BF4C2AA1EDULL;

// A named place in a frame, such as a hand or a muzzle.
typedef struct HaylenAnimation2DSpriteAtlases2DPoint {
    HaylenStruct header;
    HaylenString name;
    HaylenVec2 position;
} HaylenAnimation2DSpriteAtlases2DPoint;

// The id of the type of `HaylenAnimation2DSpriteAtlases2DPoint`, the hash of `haylen.animation2d.SpriteAtlases2D.Point`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_POINT_TYPE = 0xD027AB56689C657AULL;

// One picture of the texture.
typedef struct HaylenAnimation2DSpriteAtlases2DFrame {
    HaylenStruct header;
    HaylenString name;
    HaylenRect source;
    HaylenVec2 offset;
    HaylenVec2 originalSize;
    float duration;
    uint32_t ticks;
    bool hasPivot;
    HaylenVec2 pivot;
    const HaylenAnimation2DSpriteAtlases2DBox* boxes;
    size_t boxesCount;
    const HaylenAnimation2DSpriteAtlases2DPoint* points;
    size_t pointsCount;
    const HaylenString* events;
    size_t eventsCount;
} HaylenAnimation2DSpriteAtlases2DFrame;

// The id of the type of `HaylenAnimation2DSpriteAtlases2DFrame`, the hash of `haylen.animation2d.SpriteAtlases2D.Frame`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_FRAME_TYPE = 0x1E6A3C1D349F85E1ULL;

// An animation over frames of the atlas.
typedef struct HaylenAnimation2DSpriteAtlases2DAnimation {
    HaylenStruct header;
    HaylenString name;
    const HaylenString* frames;
    size_t framesCount;
    float framesPerSecond;
    uint32_t loop;
} HaylenAnimation2DSpriteAtlases2DAnimation;

// The id of the type of `HaylenAnimation2DSpriteAtlases2DAnimation`, the hash of `haylen.animation2d.SpriteAtlases2D.Animation`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_ANIMATION_TYPE = 0x4C98520E72C0AC52ULL;

// What an atlas is made of.
typedef struct HaylenAnimation2DSpriteAtlases2DOptions {
    HaylenStruct header;
    HaylenHandle texture;
    const HaylenAnimation2DSpriteAtlases2DFrame* frames;
    size_t framesCount;
    const HaylenAnimation2DSpriteAtlases2DAnimation* animations;
    size_t animationsCount;
} HaylenAnimation2DSpriteAtlases2DOptions;

// The id of the type of `HaylenAnimation2DSpriteAtlases2DOptions`, the hash of `haylen.animation2d.SpriteAtlases2D.Options`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_OPTIONS_TYPE = 0x232396417536B89AULL;

// What an animator reports.
enum HaylenAnimation2DSpriteAnimators2DEvent { HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_EVENT_FRAME = 0, HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_EVENT_EVENT = 1, HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_EVENT_COMPLETE = 2 };

// What an animator starts with.
typedef struct HaylenAnimation2DSpriteAnimators2DOptions {
    HaylenStruct header;
    HaylenHandle atlas;
} HaylenAnimation2DSpriteAnimators2DOptions;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DOptions`, the hash of `haylen.animation2d.SpriteAnimators2D.Options`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_OPTIONS_TYPE = 0x044C4C80CCDFAEB7ULL;

// What an animator plays.
typedef struct HaylenAnimation2DSpriteAnimators2DState {
    HaylenStruct header;
    HaylenString current;
    uint32_t frame;
    double time;
    bool playing;
    bool finished;
    uint32_t queuedCount;
    float speed;
} HaylenAnimation2DSpriteAnimators2DState;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DState`, the hash of `haylen.animation2d.SpriteAnimators2D.State`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_STATE_TYPE = 0xC1D11DE03BBFFCF4ULL;

// The frame that an animator shows.
typedef struct HaylenAnimation2DSpriteAnimators2DFrame {
    HaylenStruct header;
    HaylenRect source;
    HaylenVec2 pivot;
} HaylenAnimation2DSpriteAnimators2DFrame;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DFrame`, the hash of `haylen.animation2d.SpriteAnimators2D.Frame`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_FRAME_TYPE = 0x690E76AFB07E97E8ULL;

// A named area of the frame that shows, such as a hitbox.
typedef struct HaylenAnimation2DSpriteAnimators2DBox {
    HaylenStruct header;
    HaylenString name;
    HaylenRect area;
} HaylenAnimation2DSpriteAnimators2DBox;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DBox`, the hash of `haylen.animation2d.SpriteAnimators2D.Box`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_BOX_TYPE = 0x94E5B52BC2028444ULL;

// A named place in the frame that shows, such as a hand or a muzzle.
typedef struct HaylenAnimation2DSpriteAnimators2DPoint {
    HaylenStruct header;
    HaylenString name;
    HaylenVec2 position;
} HaylenAnimation2DSpriteAnimators2DPoint;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DPoint`, the hash of `haylen.animation2d.SpriteAnimators2D.Point`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_POINT_TYPE = 0xCF9C1E95567E566BULL;

// What a listener of an animator hears.
typedef struct HaylenAnimation2DSpriteAnimators2DMoment {
    HaylenStruct header;
    uint32_t event;
    HaylenString name;
    double time;
    uint32_t frame;
} HaylenAnimation2DSpriteAnimators2DMoment;

// The id of the type of `HaylenAnimation2DSpriteAnimators2DMoment`, the hash of `haylen.animation2d.SpriteAnimators2D.Moment`.
static const uint64_t HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_MOMENT_TYPE = 0x0B9C8787D233FFC3ULL;

// The skeleton of a character: its bones by their indices, each after its parent. It is valid during the call that received it, on the frame thread.
typedef struct HaylenAnimation2DSkeleton2DTable {
    // Returns how many bones the skeleton holds.
    uint64_t (*getBoneCount)(void* self);
    // Returns a bone by its index.
    HaylenResult (*getBone)(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DBone* result, HaylenError* error);
    // Finds a bone by its name.
    HaylenResult (*findBone)(void* self, HaylenString name, uint64_t* result, HaylenError* error);
} HaylenAnimation2DSkeleton2DTable;

// The pose of a character that a skeleton modifier moves in one update, as the clips, the constraints of the skeleton and the modifiers before it left it. A bone is an index of the skeleton that the modifier was bound to, and the space of the skeleton is the space of the node of the animator. The pose is valid during the call that received it, on the frame thread.
typedef struct HaylenAnimation2DModifierPose2DTable {
    // Returns the seconds of the update.
    float (*getDeltaSeconds)(void* self);
    // Returns the transform that takes the space of the skeleton into the world.
    void (*getWorld)(void* self, HaylenAnimation2DSkeleton2DTransform* result);
    // Returns the transform of a bone in the space of its parent.
    HaylenResult (*getTransform)(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error);
    // Sets the transform of a bone in the space of its parent, which the bones under it follow.
    HaylenResult (*setTransform)(void* self, uint64_t bone, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenError* error);
    // Returns the transform of a bone in the space of the skeleton, without the shear that a parent scaled differently on each axis gives a turned bone.
    HaylenResult (*getModelTransform)(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error);
    // Moves a bone so its transform in the space of the skeleton becomes the one given, under its parent as it is. A bone under one of scale zero shows nowhere and keeps its transform.
    HaylenResult (*setModelTransform)(void* self, uint64_t bone, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenError* error);
    // Turns a bone around its own position by an angle in the space of the skeleton, so the bones under it follow.
    HaylenResult (*rotateModel)(void* self, uint64_t bone, float radians, HaylenError* error);
    // Returns where the target of the modifier is in the space of the skeleton: the node that the app gave it, as the tree places it in this update, or the transform that the app gave it.
    void (*getTarget)(void* self, HaylenAnimation2DSkeleton2DTransform* result);
    // Takes a transform in the world into the space of the skeleton.
    HaylenResult (*toSkeleton)(void* self, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error);
} HaylenAnimation2DModifierPose2DTable;

// A kind of skeleton modifier of a plugin, which makes one modifier for each animator that an app adds it to. Every function runs on the frame thread, and a function that fails reaches the app as an error, while the pose of the character stays as its clips wrote it.
typedef struct HaylenAnimation2DSkeletonModifier2DTable {
    // Makes a modifier from its description. Fails with `invalid` and a sentence that names the key for a description that the kind does not take.
    HaylenResult (*create)(void* self, const HaylenAnimation2DSkeletonModifier2DOptions* options, uint64_t* result, HaylenError* error);
    // Finds the bones that a modifier moves in the skeleton of its animator, before its first update and again whenever the animator takes another skeleton. Fails with `invalid` and a sentence that names the bone for a skeleton that lacks it.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*bind)(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error);
    // Moves the bones of the pose for one update.
    HaylenResult (*apply)(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error);
    // Tells whether a modifier goes on moving the pose while neither the clips nor its target move, as a cape that swings on, so an app that draws only what changed draws its next frame.
    // The pointer may be null. The pose counts as still once its clips and its target rest, so an app that draws only what changed stops drawing it.
    bool (*isMoving)(void* self, uint64_t modifier);
    // Forgets what a modifier kept from the updates before, so its next update starts from the pose as it is, as after a character jumps to another place.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*reset)(void* self, uint64_t modifier, HaylenError* error);
    // Writes the values that a modifier keeps between updates, which the saved states of the animator hold, such as those that a game with rollback goes back to. A modifier that keeps nothing writes none.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*save)(void* self, uint64_t modifier, HaylenSink values, HaylenError* error);
    // Takes back the values that `save` wrote. Fails with `invalid` for values that a modifier of other bones wrote.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*restore)(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error);
    // Lets go of a modifier that no animator and no script holds anymore. The kind lets go of the modifiers that are left itself once it was removed.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, uint64_t modifier);
} HaylenAnimation2DSkeletonModifier2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation2DSkeletonModifiers2DTable`.
static const char HAYLEN_ANIMATION2D_SKELETON_MODIFIERS2D_SERVICE[] = "haylen.animation2d.SkeletonModifiers2D";

// The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the scripts of the app. The engine adds none of its own, since the inverse kinematics of 2D is a constraint of the skeleton.
typedef struct HaylenAnimation2DSkeletonModifiers2DTable {
    // Adds a kind under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject modifier, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind, whose modifiers then move nothing.
    HaylenResult (*remove)(void* self, HaylenHandle modifier, HaylenError* error);
} HaylenAnimation2DSkeletonModifiers2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation2DAnimators2DTable`.
static const char HAYLEN_ANIMATION2D_ANIMATORS2D_SERVICE[] = "haylen.animation2d.Animators2D";

// The animators of the 2D nodes, the `animator2d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose clip, time, speed, loop, pause and hold are properties of the component. This service reaches what is no property: the layers, the blend, the skeleton modifiers, the pose and the events. An animator is named by its tree and its node. A node without an animator fails with `notFound`.
typedef struct HaylenAnimation2DAnimators2DTable {
    // Gives the animator a skeleton, such as one of `Skeletons2D`, with a new pose at its rest, or takes the skeleton away. Its clip and the clips of its layers start again, and its modifiers bind to the new skeleton. Fails with `notFound` for a skeleton whose clips key a track that no plugin added and with `invalid` for one that lacks a bone that the mask of a layer names.
    HaylenResult (*setSkeleton)(void* self, uint64_t tree, uint64_t node, HaylenHandle skeleton, HaylenError* error);
    // Moves the speed of the animator evenly over the seconds of the updates, or at once for 0 seconds, so a walk slows to a stop or turns to play backward without a jump. The clips that start while it changes take it on, and setting the property `speed` ends the change.
    HaylenResult (*fadeSpeed)(void* self, uint64_t tree, uint64_t node, float speed, float seconds, HaylenError* error);
    // Adds a layer over the clip of the animator and the layers it holds, which plays a clip of the skeleton of its own from its start. Fails with `invalid` for a name that a layer holds already, a clip or a bone of the mask that the skeleton lacks, and a weight outside 0 to 1.
    HaylenResult (*addLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, const HaylenAnimationAnimatorLayer* layer, HaylenError* error);
    // Removes a layer, or does nothing without one of the name. Fails with `invalid` for a layer that the blend of the animator names.
    HaylenResult (*removeLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error);
    // Moves the weight of a layer evenly over the seconds of the updates, or at once for 0 seconds.
    HaylenResult (*fadeLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error);
    // Returns the weight of a layer as of the last update. Fails with `invalid` for a name of no layer.
    HaylenResult (*getLayerWeight)(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error);
    // Lets a blend node of `haylen.animation.BlendNodes` set the weights of layers of the animator in every update, or takes the blend away for an empty name. Fails with `notFound` for a blend node that no plugin added and with `invalid` for a layer that the animator lacks.
    HaylenResult (*setBlend)(void* self, uint64_t tree, uint64_t node, HaylenString blendNode, const HaylenString* layers, size_t layersCount, HaylenError* error);
    // Moves the parameter that the blend node of the animator reads, such as the speed of a character in its first number.
    HaylenResult (*setBlendParameter)(void* self, uint64_t tree, uint64_t node, HaylenVec2 parameter, HaylenError* error);
    // Adds a skeleton modifier after those that the animator holds, made from its description as a script makes one. Fails with `invalid` for a kind that nothing added, a description that the kind refuses, a bone that the skeleton lacks and a name that a modifier holds already.
    HaylenResult (*addModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenVariant description, const HaylenAnimation2DAnimators2DModifierOptions* options, HaylenError* error);
    // Removes a skeleton modifier, or does nothing without one of the name. Once the last one leaves, the pose is again what the clips wrote.
    HaylenResult (*removeModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error);
    // Moves the weight of a skeleton modifier evenly over the seconds of the updates, or at once for 0 seconds.
    HaylenResult (*fadeModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error);
    // Returns the weight of a skeleton modifier as of the last update. Fails with `invalid` for a name of no modifier.
    HaylenResult (*getModifierWeight)(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error);
    // Hands over the bones of the skeleton of the animator in the order of their indices, or none without a skeleton.
    HaylenResult (*getBones)(void* self, uint64_t tree, uint64_t node, HaylenSink bones, HaylenError* error);
    // Reads the transforms of every bone of the pose in one call, as of the last update, five floats for each bone in the order of `getBones`: `x`, `y`, the rotation in radians and the scale along each axis. The clips write the pose again in every update, so only a skeleton modifier moves its bones. Fails with `invalid` for a view of another size and for an animator without a skeleton.
    HaylenResult (*readPose)(void* self, uint64_t tree, uint64_t node, uint32_t space, varn_dataview* values, HaylenError* error);
    // Makes a player that plays a state graph on the clip of the animator, or on one of its layers, so players on several layers make layers of states. It enters the initial state. Fails with `invalid` for a clip that the skeleton lacks and for a blend tree on a layer.
    HaylenResult (*makeStateGraphPlayer)(void* self, uint64_t tree, uint64_t node, HaylenHandle graph, HaylenString layer, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Makes the part that saves the clips, the layers and the pose of an animator for `haylen.core.Snapshots` or a store of `haylen.core.SnapshotStores`. The part stays until its owner ends, so add it to the snapshots under the same owner.
    HaylenResult (*makeSnapshotPart)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenObject* result, HaylenError* error);
} HaylenAnimation2DAnimators2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation2DSkeletons2DTable`.
static const char HAYLEN_ANIMATION2D_SKELETONS2D_SERVICE[] = "haylen.animation2d.Skeletons2D";

// The 2D skeletons that plugins make while the app runs, such as the character of an editor or of a server, and those of the files that the app loads. A skeleton holds the bones, the slots, the skins, the constraints and the clips that many characters share, and it stays as it was made. It lives until it is released or its owner ends, and for as long as an animator or a script holds it.
typedef struct HaylenAnimation2DSkeletons2DTable {
    // Makes a skeleton from the document that a `.skeleton2d` file holds, over an atlas that holds the frames of its attachments. Fails with `invalid` and a sentence that says what is wrong with the document, such as a slot on a bone that it lacks.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation2DSkeletons2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns a skeleton as an object of the registered type `Skeleton2D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `Skeleton2D` of `haylen.animation2d`. An asset type of a plugin whose `value` is `Skeleton2D` hands it out too. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle skeleton, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a skeleton that a script, C++ or `haylen.assets.Assets` handed over as an object of the registered type `Skeleton2D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a skeleton go, which its animators keep for as long as they play it.
    HaylenResult (*release)(void* self, HaylenHandle skeleton, HaylenError* error);
} HaylenAnimation2DSkeletons2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation2DSpriteAtlases2DTable`.
static const char HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_SERVICE[] = "haylen.animation2d.SpriteAtlases2D";

// The sprite atlases that plugins make while the app runs, such as the sheet of an editor or the frames that a plugin paints, and those of the files that the app loads. An atlas names the frames of one texture and the animations that play them, and it stays as it was made. It lives until it is released or its owner ends, and for as long as a skeleton or a script holds it.
typedef struct HaylenAnimation2DSpriteAtlases2DTable {
    // Makes an atlas of a texture, its frames and its animations. Fails with `invalid` for a frame outside the texture, a name given twice, an animation without frames or with one that the atlas lacks, and a frame that lasts no time.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation2DSpriteAtlases2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns an atlas as an object of the registered type `SpriteAtlas2D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `SpriteAtlas2D` of `haylen.animation2d`. An asset type of a plugin whose `value` is `SpriteAtlas2D` hands it out too. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle atlas, HaylenInstance* result, HaylenError* error);
    // Returns a handle of an atlas that a script, C++ or `haylen.assets.Assets` handed over as an object of the registered type `SpriteAtlas2D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets an atlas go, whose texture returns once no skeleton, animation or script holds it.
    HaylenResult (*release)(void* self, HaylenHandle atlas, HaylenError* error);
} HaylenAnimation2DSpriteAtlases2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation2DSpriteAnimators2DTable`.
static const char HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_SERVICE[] = "haylen.animation2d.SpriteAnimators2D";

// The sprite animators, each of which plays named sprite animations and tells the frame that shows, such as the walk of a character of frames or an explosion. An animator moves only when `update` or `step` moves it, and `show` puts its frame on the sprite of a node, while a plugin that draws by itself reads the frame with `getFrame`. It lives until it is released or its owner ends, and for as long as a state graph player or a script holds it.
typedef struct HaylenAnimation2DSpriteAnimators2DTable {
    // Makes an animator, which plays nothing until `play`.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation2DSpriteAnimators2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Gives an animator an animation of an atlas under a name, in place of the one of that name, which keeps its time while it plays. Fails with `invalid` for an animation that the atlas lacks.
    HaylenResult (*add)(void* self, HaylenHandle animator, HaylenString name, HaylenHandle atlas, HaylenString animation, HaylenError* error);
    // Switches to an animation and clears the queue. The animation that plays already keeps its time. Fails with `invalid` for an animation that the animator lacks.
    HaylenResult (*play)(void* self, HaylenHandle animator, HaylenString name, HaylenError* error);
    // Plays an animation from its first frame, also the one that plays already, and clears the queue. Fails with `invalid` for an animation that the animator lacks.
    HaylenResult (*restart)(void* self, HaylenHandle animator, HaylenString name, HaylenError* error);
    // Plays an animation once the pass that plays ends, after those that wait already, or at once when nothing plays. Fails with `invalid` for an animation that the animator lacks.
    HaylenResult (*queue)(void* self, HaylenHandle animator, HaylenString name, HaylenError* error);
    // Forgets the animations that wait.
    HaylenResult (*clearQueue)(void* self, HaylenHandle animator, HaylenError* error);
    // Holds the time of the animator where it stands, whatever it plays, until `resume`.
    HaylenResult (*pause)(void* self, HaylenHandle animator, HaylenError* error);
    // Lets the time of an animator that `pause` holds go on.
    HaylenResult (*resume)(void* self, HaylenHandle animator, HaylenError* error);
    // Moves the animation to a time, without events. Fails with `invalid` for a time that is not finite.
    HaylenResult (*setTime)(void* self, HaylenHandle animator, double time, HaylenError* error);
    // Sets how fast the animations play. Fails with `invalid` for a speed that is not finite.
    HaylenResult (*setSpeed)(void* self, HaylenHandle animator, float speed, HaylenError* error);
    // Sets the point that the frames without a pivot of their own stand on. Fails with `invalid` for one that is not finite.
    HaylenResult (*setPivot)(void* self, HaylenHandle animator, HaylenVec2 pivot, HaylenError* error);
    // Moves the animation by seconds. Fails with `invalid` for an animation that counts ticks and for seconds that are not finite, and with `failed` for a listener that fails.
    HaylenResult (*update)(void* self, HaylenHandle animator, float deltaSeconds, HaylenError* error);
    // Moves an animation that counts ticks, such as in a fighting game with fixed steps. Fails with `invalid` for an animation that counts seconds, and with `failed` for a listener that fails.
    HaylenResult (*step)(void* self, HaylenHandle animator, uint32_t ticks, HaylenError* error);
    // Returns what an animator plays, whose text is valid until the animator plays another animation.
    HaylenResult (*getState)(void* self, HaylenHandle animator, HaylenAnimation2DSpriteAnimators2DState* result, HaylenError* error);
    // Puts the frame on the component `sprite2d` of a node: its texture, source, size and pivot. The place, the scale, the color and the flips of the sprite stay. Does nothing before the first animation.
    HaylenResult (*show)(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenError* error);
    // Returns the frame that shows, for a plugin that draws it. Fails with `notFound` before the first animation.
    HaylenResult (*getFrame)(void* self, HaylenHandle animator, HaylenAnimation2DSpriteAnimators2DFrame* result, HaylenError* error);
    // Returns a handle of the texture that the frame that shows is part of, which stays the same while one atlas gives the animations. Fails with `notFound` before the first animation.
    HaylenResult (*getTexture)(void* self, HaylenHandle animator, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Hands over the boxes of the frame that shows, placed by the sprite that shows it.
    HaylenResult (*getBoxes)(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenSink boxes, HaylenError* error);
    // Hands over the points of the frame that shows, placed by the sprite that shows it.
    HaylenResult (*getPoints)(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenSink points, HaylenError* error);
    // Makes a player that plays a state graph on the animator, whose animations switch at once. It enters the initial state. Fails with `invalid` for an animation that the animator lacks and for a blend tree.
    HaylenResult (*makeStateGraphPlayer)(void* self, HaylenHandle animator, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Calls a listener on every event of a kind of an animator, inside the call that moves it, until the animator is gone or the owner ends. An error of the listener reaches the caller that moves the animator.
    HaylenResult (*listen)(void* self, HaylenHandle animator, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Returns an animator as an object of the registered type `SpriteAnimator2D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `SpriteAnimator2D` of `haylen.animation2d` without a sprite of its own. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle animator, HaylenInstance* result, HaylenError* error);
    // Returns a handle of an animator that a script or C++ handed over as an object of the registered type `SpriteAnimator2D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets an animator go, whose sprite keeps the frame that it shows.
    HaylenResult (*release)(void* self, HaylenHandle animator, HaylenError* error);
} HaylenAnimation2DSpriteAnimators2DTable;

#ifdef __cplusplus
}
#endif
