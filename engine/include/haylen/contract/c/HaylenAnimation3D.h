// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `77abf62114b7dae1af9e7c6e0317521c6735ca5d4d249f7db46c6f7c232952b0`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenXr.h"

#ifdef __cplusplus
extern "C" {
#endif

// The animation of 3D, which the built-in plugin `haylen.animation3d` provides: the kinds of skeleton modifiers that plugins add by name, each of which moves the bones of the characters after their clips, such as a solver of inverse kinematics, a simulation of cloth and hair over bones or the poses of a motion capture, the animators of the 3D nodes with their clips, their layers, their modifiers, their poses and their events, the skeletons and the clips that plugins make while the app runs, and the timelines of cinema scenes with their players.

// A place, a turn and a scale, such as those of a bone in the space of its parent.
typedef struct HaylenAnimation3DSkeleton3DTransform {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 scale;
} HaylenAnimation3DSkeleton3DTransform;

// The id of the type of `HaylenAnimation3DSkeleton3DTransform`, the hash of `haylen.animation3d.Skeleton3D.Transform`.
static const uint64_t HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE = 0x2D41315E535B8BE9ULL;

// A bone of a skeleton.
typedef struct HaylenAnimation3DSkeleton3DBone {
    HaylenStruct header;
    HaylenString name;
    int64_t parent;
    HaylenAnimation3DSkeleton3DTransform rest;
} HaylenAnimation3DSkeleton3DBone;

// The id of the type of `HaylenAnimation3DSkeleton3DBone`, the hash of `haylen.animation3d.Skeleton3D.Bone`.
static const uint64_t HAYLEN_ANIMATION3D_SKELETON3D_BONE_TYPE = 0xCD4DBEA324A3E9ADULL;

// A ray in the world.
typedef struct HaylenAnimation3DModifierPose3DRay {
    HaylenStruct header;
    HaylenVec3 origin;
    HaylenVec3 direction;
    float length;
} HaylenAnimation3DModifierPose3DRay;

// The id of the type of `HaylenAnimation3DModifierPose3DRay`, the hash of `haylen.animation3d.ModifierPose3D.Ray`.
static const uint64_t HAYLEN_ANIMATION3D_MODIFIER_POSE3D_RAY_TYPE = 0x1D8EBB67B4F46FE6ULL;

// Where a ray meets the ground.
typedef struct HaylenAnimation3DModifierPose3DGroundHit {
    HaylenStruct header;
    bool found;
    HaylenVec3 point;
    HaylenVec3 normal;
} HaylenAnimation3DModifierPose3DGroundHit;

// The id of the type of `HaylenAnimation3DModifierPose3DGroundHit`, the hash of `haylen.animation3d.ModifierPose3D.GroundHit`.
static const uint64_t HAYLEN_ANIMATION3D_MODIFIER_POSE3D_GROUND_HIT_TYPE = 0xC7E0FFA44FBDC3DAULL;

// A face that a session of XR tracks.
typedef struct HaylenAnimation3DModifierPose3DTrackedFace {
    HaylenStruct header;
    HaylenXrTrackingFace face;
    const float* weights;
    size_t weightsCount;
} HaylenAnimation3DModifierPose3DTrackedFace;

// The id of the type of `HaylenAnimation3DModifierPose3DTrackedFace`, the hash of `haylen.animation3d.ModifierPose3D.TrackedFace`.
static const uint64_t HAYLEN_ANIMATION3D_MODIFIER_POSE3D_TRACKED_FACE_TYPE = 0x881E3B9F4DD2EBC1ULL;

// What an app asks of a new modifier.
typedef struct HaylenAnimation3DSkeletonModifier3DOptions {
    HaylenStruct header;
    HaylenVariant description;
} HaylenAnimation3DSkeletonModifier3DOptions;

// The id of the type of `HaylenAnimation3DSkeletonModifier3DOptions`, the hash of `haylen.animation3d.SkeletonModifier3D.Options`.
static const uint64_t HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_OPTIONS_TYPE = 0x980EA69AEAD5316AULL;

// A run of the values that a modifier keeps between updates.
typedef struct HaylenAnimation3DSkeletonModifier3DValues {
    HaylenStruct header;
    const float* values;
    size_t valuesCount;
} HaylenAnimation3DSkeletonModifier3DValues;

// The id of the type of `HaylenAnimation3DSkeletonModifier3DValues`, the hash of `haylen.animation3d.SkeletonModifier3D.Values`.
static const uint64_t HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_VALUES_TYPE = 0xB69CE9CE928D82FAULL;

// The space of the transforms that a read of a pose gives.
enum HaylenAnimation3DAnimators3DPoseSpace { HAYLEN_ANIMATION3D_ANIMATORS3D_POSE_SPACE_LOCAL = 0, HAYLEN_ANIMATION3D_ANIMATORS3D_POSE_SPACE_MODEL = 1 };

// How an animator takes a skeleton modifier.
typedef struct HaylenAnimation3DAnimators3DModifierOptions {
    HaylenStruct header;
    float weight;
    uint64_t targetNode;
    HaylenAnimation3DSkeleton3DTransform target;
} HaylenAnimation3DAnimators3DModifierOptions;

// The id of the type of `HaylenAnimation3DAnimators3DModifierOptions`, the hash of `haylen.animation3d.Animators3D.ModifierOptions`.
static const uint64_t HAYLEN_ANIMATION3D_ANIMATORS3D_MODIFIER_OPTIONS_TYPE = 0xEFDB90F059BBCEDBULL;

// How an animator crossfades into a clip.
typedef struct HaylenAnimation3DAnimators3DCrossfade {
    HaylenStruct header;
    float seconds;
    HaylenString curve;
    bool sync;
    bool setsTime;
    float time;
} HaylenAnimation3DAnimators3DCrossfade;

// The id of the type of `HaylenAnimation3DAnimators3DCrossfade`, the hash of `haylen.animation3d.Animators3D.Crossfade`.
static const uint64_t HAYLEN_ANIMATION3D_ANIMATORS3D_CROSSFADE_TYPE = 0xC3548730E333CC44ULL;

// What of the motion of the root bone leaves the pose.
typedef struct HaylenAnimation3DAnimators3DRootMotion {
    HaylenStruct header;
    HaylenString bone;
    bool vertical;
    bool rotation;
    bool moveNode;
} HaylenAnimation3DAnimators3DRootMotion;

// The id of the type of `HaylenAnimation3DAnimators3DRootMotion`, the hash of `haylen.animation3d.Animators3D.RootMotion`.
static const uint64_t HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_MOTION_TYPE = 0xCA870FDC29DD95F4ULL;

// The motion of the root bone in the last update.
typedef struct HaylenAnimation3DAnimators3DRootDelta {
    HaylenStruct header;
    HaylenVec3 position;
    float turn;
    float seconds;
} HaylenAnimation3DAnimators3DRootDelta;

// The id of the type of `HaylenAnimation3DAnimators3DRootDelta`, the hash of `haylen.animation3d.Animators3D.RootDelta`.
static const uint64_t HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_DELTA_TYPE = 0xEBACFA66F1028AD0ULL;

// What a skeleton is made of.
typedef struct HaylenAnimation3DSkeletons3DOptions {
    HaylenStruct header;
    const HaylenAnimation3DSkeleton3DBone* bones;
    size_t bonesCount;
} HaylenAnimation3DSkeletons3DOptions;

// The id of the type of `HaylenAnimation3DSkeletons3DOptions`, the hash of `haylen.animation3d.Skeletons3D.Options`.
static const uint64_t HAYLEN_ANIMATION3D_SKELETONS3D_OPTIONS_TYPE = 0x1CB57F2A5403088AULL;

// What a key of a track holds, with the floats of one value.
enum HaylenAnimation3DClips3DKeyType { HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_NUMBER = 0, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_VEC2 = 1, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_VEC3 = 2, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_VEC4 = 3, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_QUAT = 4, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_COLOR = 5, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_WEIGHTS = 6, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_BOOLEAN = 7, HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_STRING = 8 };

// The keys of one property of one target.
typedef struct HaylenAnimation3DClips3DTrack {
    HaylenStruct header;
    HaylenString target;
    HaylenString property;
    uint32_t type;
    uint32_t interpolation;
    const float* times;
    size_t timesCount;
    const float* values;
    size_t valuesCount;
    const float* handles;
    size_t handlesCount;
    const HaylenString* strings;
    size_t stringsCount;
    bool limits;
    float min;
    float max;
} HaylenAnimation3DClips3DTrack;

// The id of the type of `HaylenAnimation3DClips3DTrack`, the hash of `haylen.animation3d.Clips3D.Track`.
static const uint64_t HAYLEN_ANIMATION3D_CLIPS3D_TRACK_TYPE = 0x46CD10B05BE83230ULL;

// A named moment of a clip, such as a footstep, which the event `event` of the component `animator3d` tells.
typedef struct HaylenAnimation3DClips3DEvent {
    HaylenStruct header;
    float time;
    HaylenString name;
    HaylenVariant data;
} HaylenAnimation3DClips3DEvent;

// The id of the type of `HaylenAnimation3DClips3DEvent`, the hash of `haylen.animation3d.Clips3D.Event`.
static const uint64_t HAYLEN_ANIMATION3D_CLIPS3D_EVENT_TYPE = 0xF642FB2DABE7B673ULL;

// What a clip is made of.
typedef struct HaylenAnimation3DClips3DOptions {
    HaylenStruct header;
    HaylenString name;
    const HaylenAnimation3DClips3DTrack* tracks;
    size_t tracksCount;
    const HaylenAnimation3DClips3DEvent* events;
    size_t eventsCount;
    float duration;
} HaylenAnimation3DClips3DOptions;

// The id of the type of `HaylenAnimation3DClips3DOptions`, the hash of `haylen.animation3d.Clips3D.Options`.
static const uint64_t HAYLEN_ANIMATION3D_CLIPS3D_OPTIONS_TYPE = 0x1A2934160A5FD061ULL;

// What a timeline is made of.
typedef struct HaylenAnimation3DTimelines3DOptions {
    HaylenStruct header;
    HaylenString document;
} HaylenAnimation3DTimelines3DOptions;

// The id of the type of `HaylenAnimation3DTimelines3DOptions`, the hash of `haylen.animation3d.Timelines3D.Options`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE = 0xA9816D11C66AF26EULL;

// What a timeline is.
typedef struct HaylenAnimation3DTimelines3DInfo {
    HaylenStruct header;
    HaylenString name;
    float duration;
} HaylenAnimation3DTimelines3DInfo;

// The id of the type of `HaylenAnimation3DTimelines3DInfo`, the hash of `haylen.animation3d.Timelines3D.Info`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_INFO_TYPE = 0x98D37AB9486242ACULL;

// A stretch of a timeline in which the animator of a node shows a clip.
typedef struct HaylenAnimation3DTimelines3DClip {
    HaylenStruct header;
    HaylenString node;
    float start;
    float duration;
    HaylenString clip;
    float offset;
    float speed;
    HaylenString ease;
} HaylenAnimation3DTimelines3DClip;

// The id of the type of `HaylenAnimation3DTimelines3DClip`, the hash of `haylen.animation3d.Timelines3D.Clip`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_CLIP_TYPE = 0x17280D8889123536ULL;

// A cut of a timeline to a camera, which it shows until the next cut.
typedef struct HaylenAnimation3DTimelines3DCamera {
    HaylenStruct header;
    float time;
    HaylenString node;
} HaylenAnimation3DTimelines3DCamera;

// The id of the type of `HaylenAnimation3DTimelines3DCamera`, the hash of `haylen.animation3d.Timelines3D.Camera`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_CAMERA_TYPE = 0xE60B60255CF63FFFULL;

// A stretch of a timeline in which the sound of a node plays.
typedef struct HaylenAnimation3DTimelines3DSound {
    HaylenStruct header;
    HaylenString node;
    float start;
    float duration;
    HaylenString sound;
    float offset;
} HaylenAnimation3DTimelines3DSound;

// The id of the type of `HaylenAnimation3DTimelines3DSound`, the hash of `haylen.animation3d.Timelines3D.Sound`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_SOUND_TYPE = 0xEF6ABC346D39E07FULL;

// A moment that a timeline reports as it passes it.
typedef struct HaylenAnimation3DTimelines3DEvent {
    HaylenStruct header;
    float time;
    HaylenString name;
    HaylenString data;
} HaylenAnimation3DTimelines3DEvent;

// The id of the type of `HaylenAnimation3DTimelines3DEvent`, the hash of `haylen.animation3d.Timelines3D.Event`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_EVENT_TYPE = 0x2E5429867DA86918ULL;

// A value of a node that a timeline moves.
typedef struct HaylenAnimation3DTimelines3DProperty {
    HaylenStruct header;
    HaylenString node;
    HaylenString component;
    HaylenString property;
} HaylenAnimation3DTimelines3DProperty;

// The id of the type of `HaylenAnimation3DTimelines3DProperty`, the hash of `haylen.animation3d.Timelines3D.Property`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_PROPERTY_TYPE = 0x812FE589A895A039ULL;

// A value of a property at a time.
typedef struct HaylenAnimation3DTimelines3DKey {
    HaylenStruct header;
    float time;
    HaylenString value;
    uint32_t interpolation;
    HaylenString ease;
} HaylenAnimation3DTimelines3DKey;

// The id of the type of `HaylenAnimation3DTimelines3DKey`, the hash of `haylen.animation3d.Timelines3D.Key`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINES3D_KEY_TYPE = 0xF3054B9AA7377E4FULL;

// What a player reports.
enum HaylenAnimation3DTimelinePlayers3DEvent { HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_EVENT_EVENT = 0, HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_EVENT_COMPLETE = 1, HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_EVENT_CAMERA_CUT = 2 };

// What a player plays and where it starts. It plays once at the speed 1 until `setLoop` and `setSpeed` say otherwise.
typedef struct HaylenAnimation3DTimelinePlayers3DOptions {
    HaylenStruct header;
    HaylenHandle timeline;
    uint64_t tree;
    uint64_t root;
    float time;
    bool paused;
} HaylenAnimation3DTimelinePlayers3DOptions;

// The id of the type of `HaylenAnimation3DTimelinePlayers3DOptions`, the hash of `haylen.animation3d.TimelinePlayers3D.Options`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_OPTIONS_TYPE = 0xD79005061DEF74D9ULL;

// Where a player stands.
typedef struct HaylenAnimation3DTimelinePlayers3DState {
    HaylenStruct header;
    HaylenString name;
    float duration;
    float time;
    float speed;
    uint32_t loop;
    bool paused;
    bool finished;
    uint64_t camera;
} HaylenAnimation3DTimelinePlayers3DState;

// The id of the type of `HaylenAnimation3DTimelinePlayers3DState`, the hash of `haylen.animation3d.TimelinePlayers3D.State`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_STATE_TYPE = 0x0052E2EAB30D1572ULL;

// What a listener of a player hears.
typedef struct HaylenAnimation3DTimelinePlayers3DMoment {
    HaylenStruct header;
    uint32_t event;
    HaylenString name;
    float time;
    HaylenVariant data;
    uint64_t camera;
} HaylenAnimation3DTimelinePlayers3DMoment;

// The id of the type of `HaylenAnimation3DTimelinePlayers3DMoment`, the hash of `haylen.animation3d.TimelinePlayers3D.Moment`.
static const uint64_t HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_MOMENT_TYPE = 0x596A84F24881B739ULL;

// The skeleton of a character: its bones by their indices, each after its parent. It is valid during the call that received it, on the frame thread.
typedef struct HaylenAnimation3DSkeleton3DTable {
    // Returns how many bones the skeleton holds.
    uint64_t (*getBoneCount)(void* self);
    // Returns a bone by its index.
    HaylenResult (*getBone)(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DBone* result, HaylenError* error);
    // Finds a bone by its name.
    HaylenResult (*findBone)(void* self, HaylenString name, uint64_t* result, HaylenError* error);
} HaylenAnimation3DSkeleton3DTable;

// The pose of a character that a skeleton modifier moves in one update, as the clips and the modifiers before it left it. A bone is an index of the skeleton that the modifier was bound to, and the space of the skeleton is the space of the node of the animator. The pose is valid during the call that received it, on the frame thread.
typedef struct HaylenAnimation3DModifierPose3DTable {
    // Returns the seconds of the update.
    float (*getDeltaSeconds)(void* self);
    // Returns the transform that takes the space of the skeleton into the world.
    void (*getWorld)(void* self, HaylenAnimation3DSkeleton3DTransform* result);
    // Returns the transform of a bone in the space of its parent.
    HaylenResult (*getLocal)(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error);
    // Sets the transform of a bone in the space of its parent, which the bones under it follow.
    HaylenResult (*setLocal)(void* self, uint64_t bone, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenError* error);
    // Returns the transform of a bone in the space of the skeleton.
    HaylenResult (*getModel)(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error);
    // Moves a bone so its transform in the space of the skeleton becomes the one given, under its parent as it is. A bone under one of scale zero shows nowhere and keeps its transform.
    HaylenResult (*setModel)(void* self, uint64_t bone, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenError* error);
    // Turns a bone around its own position by a rotation in the space of the skeleton, so the bones under it follow.
    HaylenResult (*rotateModel)(void* self, uint64_t bone, HaylenQuat rotation, HaylenError* error);
    // Returns the direction from a bone toward its first child at rest, which joints twist around, or the y axis for a bone without a child away from it.
    HaylenResult (*getBoneAxis)(void* self, uint64_t bone, HaylenVec3* result, HaylenError* error);
    // Returns where the target of the modifier is in the space of the skeleton: the node that the app gave it, as the tree places it in this update, or the transform that the app gave it.
    void (*getTarget)(void* self, HaylenAnimation3DSkeleton3DTransform* result);
    // Takes a transform in the world into the space of the skeleton, at any scale of the skeleton but zero, also one that differs between axes.
    HaylenResult (*toSkeleton)(void* self, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error);
    // Casts a ray against the ground under the character, which is the bodies of its physics world unless a plugin provides another ground, and finds the closest hit. It finds none in an app without a ground. Fails with `invalid` for a category that the app lacks.
    HaylenResult (*castGround)(void* self, const HaylenAnimation3DModifierPose3DRay* ray, const HaylenString* categories, size_t categoriesCount, HaylenAnimation3DModifierPose3DGroundHit* result, HaylenError* error);
    // Reads a hand of the person that a session of XR tracks in this update.
    HaylenResult (*readHand)(void* self, uint32_t handedness, HaylenSink joints, HaylenXrTrackingHand* result, HaylenError* error);
    // Reads the joints of the body of the person that a session of XR tracks in this update.
    HaylenResult (*readBody)(void* self, HaylenSink joints, HaylenError* error);
    // Reads the face of the person that a session of XR tracks in this update.
    HaylenResult (*readFace)(void* self, HaylenAnimation3DModifierPose3DTrackedFace* result, HaylenError* error);
} HaylenAnimation3DModifierPose3DTable;

// A kind of skeleton modifier of a plugin, which makes one modifier for each animator that an app adds it to. Every function runs on the frame thread, and a function that fails reaches the app as an error, while the pose of the character stays as its clips wrote it.
typedef struct HaylenAnimation3DSkeletonModifier3DTable {
    // Makes a modifier from its description. Fails with `invalid` and a sentence that names the key for a description that the kind does not take.
    HaylenResult (*create)(void* self, const HaylenAnimation3DSkeletonModifier3DOptions* options, uint64_t* result, HaylenError* error);
    // Finds the bones that a modifier moves in the skeleton of its animator, before its first update and again whenever the animator takes another skeleton. Fails with `invalid` and a sentence that names the bone for a skeleton that lacks it.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*bind)(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error);
    // Moves the bones of the pose for one update.
    HaylenResult (*apply)(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error);
    // Tells whether a modifier goes on moving the pose while neither the clips nor its target move, as a spring that swings on, so an app that draws only what changed draws its next frame.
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
    // Moves the points of the world that a modifier keeps, such as those of a swinging chain, to an origin moved by the offset, so each one becomes smaller by it, as the origin of a tree of 3D nodes moves.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*shiftOrigin)(void* self, uint64_t modifier, HaylenDVec3 offset, HaylenError* error);
    // Lets go of a modifier that no animator and no script holds anymore. The kind lets go of the modifiers that are left itself once it was removed.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, uint64_t modifier);
} HaylenAnimation3DSkeletonModifier3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DSkeletonModifiers3DTable`.
static const char HAYLEN_ANIMATION3D_SKELETON_MODIFIERS3D_SERVICE[] = "haylen.animation3d.SkeletonModifiers3D";

// The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the engine, such as `twoBone` and `lookAt`.
typedef struct HaylenAnimation3DSkeletonModifiers3DTable {
    // Adds a kind under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject modifier, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind, whose modifiers then move nothing.
    HaylenResult (*remove)(void* self, HaylenHandle modifier, HaylenError* error);
} HaylenAnimation3DSkeletonModifiers3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DAnimators3DTable`.
static const char HAYLEN_ANIMATION3D_ANIMATORS3D_SERVICE[] = "haylen.animation3d.Animators3D";

// The animators of the 3D nodes, the `animator3d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose clip, time, speed, loop, pause and hold are properties of the component. This service reaches what is no property: the skeleton and the clips, the crossfades, the layers, the blend, the skeleton modifiers, the motion of the root bone, the pose and the events. An animator is named by its tree and its node. A node without an animator fails with `notFound`.
typedef struct HaylenAnimation3DAnimators3DTable {
    // Gives the animator a skeleton, such as one of `Skeletons3D`, with a new pose at its rest, or takes the skeleton away. The clips and the layers play on over the new pose, and the modifiers bind to the new skeleton. Fails with `invalid` for a skeleton that lacks a bone that the mask of a layer, the root motion or a modifier names, and the animator then keeps the skeleton that it had.
    HaylenResult (*setSkeleton)(void* self, uint64_t tree, uint64_t node, HaylenHandle skeleton, HaylenError* error);
    // Adds a clip to those that the animator plays by their names, which its clip and its layers then name, and starts it when the animator names it and plays nothing. Fails with `invalid` for a clip without a name, a name that the animator holds already and a clip that keys a property that a component of the subtree lacks.
    HaylenResult (*addClip)(void* self, uint64_t tree, uint64_t node, HaylenHandle clip, HaylenError* error);
    // Removes the clip of a name, or does nothing without one. The animator stops when it plays that clip and keeps its name, so the clip plays again once a clip of the name returns.
    HaylenResult (*removeClip)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error);
    // Plays a clip while the clip that plays fades out. Fails with `invalid` for a clip that the animator lacks, seconds below zero and a time outside the clip, and the animator then plays on as it was.
    HaylenResult (*crossfade)(void* self, uint64_t tree, uint64_t node, HaylenString clip, const HaylenAnimation3DAnimators3DCrossfade* options, HaylenError* error);
    // Adds a layer over the clip of the animator and the layers it holds, which plays a clip of the animator of its own from its start. An additive layer adds a clip that holds the differences from a pose. Fails with `invalid` for a name that a layer holds already, a clip that the animator lacks, a bone of the mask that the skeleton lacks, and a weight outside 0 to 1.
    HaylenResult (*addLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, const HaylenAnimationAnimatorLayer* layer, HaylenError* error);
    // Removes a layer, or does nothing without one of the name. Fails with `invalid` for a layer that the blend of the animator names.
    HaylenResult (*removeLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error);
    // Moves the weight of a layer evenly over the seconds of the updates, or at once for 0 seconds.
    HaylenResult (*fadeLayer)(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error);
    // Returns the weight of a layer as of the last update. Fails with `invalid` for a name of no layer.
    HaylenResult (*getLayerWeight)(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error);
    // Moves the speed of the animator evenly over the seconds of the updates, or at once for 0 seconds, so a walk slows to a stop or turns to play backward without a jump. The clips that start while it changes take it on, and setting the property `speed` ends the change.
    HaylenResult (*fadeSpeed)(void* self, uint64_t tree, uint64_t node, float speed, float seconds, HaylenError* error);
    // Lets a blend node of `haylen.animation.BlendNodes` set the weights of layers of the animator in every update, or takes the blend away for an empty name. Fails with `notFound` for a blend node that no plugin added and with `invalid` for a layer that the animator lacks.
    HaylenResult (*setBlend)(void* self, uint64_t tree, uint64_t node, HaylenString blendNode, const HaylenString* layers, size_t layersCount, HaylenError* error);
    // Moves the parameter that the blend node of the animator reads, such as the speed of a character in its first number.
    HaylenResult (*setBlendParameter)(void* self, uint64_t tree, uint64_t node, HaylenVec2 parameter, HaylenError* error);
    // Adds a skeleton modifier after those that the animator holds, made from its description as a script makes one. Fails with `invalid` for a kind that nothing added, a description that the kind refuses, a bone that the skeleton lacks and a name that a modifier holds already.
    HaylenResult (*addModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenVariant description, const HaylenAnimation3DAnimators3DModifierOptions* options, HaylenError* error);
    // Removes a skeleton modifier, or does nothing without one of the name. Once the last one leaves, the pose is again what the clips wrote.
    HaylenResult (*removeModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error);
    // Moves the weight of a skeleton modifier evenly over the seconds of the updates, or at once for 0 seconds.
    HaylenResult (*fadeModifier)(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error);
    // Returns the weight of a skeleton modifier as of the last update. Fails with `invalid` for a name of no modifier.
    HaylenResult (*getModifierWeight)(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error);
    // Takes the motion of the root bone out of the pose, so a walk that the clip carries across the ground moves the node or the character of the plugin. Fails with `invalid` for a bone that the skeleton lacks.
    HaylenResult (*setRootMotion)(void* self, uint64_t tree, uint64_t node, const HaylenAnimation3DAnimators3DRootMotion* motion, HaylenError* error);
    // Returns the motion that the root bone carried in the last update, such as for the character of a physics engine, or none without a root motion.
    HaylenResult (*getRootDelta)(void* self, uint64_t tree, uint64_t node, HaylenAnimation3DAnimators3DRootDelta* result, HaylenError* error);
    // Hands over the bones of the skeleton of the animator in the order of their indices, or none without a skeleton.
    HaylenResult (*getBones)(void* self, uint64_t tree, uint64_t node, HaylenSink bones, HaylenError* error);
    // Reads the transforms of every bone of the pose in one call, as of the last update, ten floats for each bone in the order of `getBones`: the position in meters, the rotation as the quaternion `x`, `y`, `z`, `w` and the scale. In the space of the skeleton, a transform leaves out the shear that a parent scaled differently on each axis gives a turned bone. The clips write the pose again in every update, so only a skeleton modifier moves its bones. Fails with `invalid` for a view of another size and for an animator without a skeleton.
    HaylenResult (*readPose)(void* self, uint64_t tree, uint64_t node, uint32_t space, varn_dataview* values, HaylenError* error);
    // Makes a player that plays a state graph on the animator. It enters the initial state. Fails with `invalid` for a clip that the animator lacks.
    HaylenResult (*makeStateGraphPlayer)(void* self, uint64_t tree, uint64_t node, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Makes the part that saves the clips, the layers and the pose of an animator for `haylen.core.Snapshots` or a store of `haylen.core.SnapshotStores`. The part stays until its owner ends, so add it to the snapshots under the same owner.
    HaylenResult (*makeSnapshotPart)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenObject* result, HaylenError* error);
} HaylenAnimation3DAnimators3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DSkeletons3DTable`.
static const char HAYLEN_ANIMATION3D_SKELETONS3D_SERVICE[] = "haylen.animation3d.Skeletons3D";

// The 3D skeletons that plugins make while the app runs, such as the character of an editor or of a motion capture, and those of the models that the app loads. A skeleton holds the bones that many characters share, and it stays as it was made. It lives until it is released or its owner ends, and for as long as an animator, a model or a script holds it.
typedef struct HaylenAnimation3DSkeletons3DTable {
    // Makes a skeleton of its bones. Fails with `invalid` for no bones, a name that is empty or taken, a parent that does not come before its bone and a rest pose that is not finite.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation3DSkeletons3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns a skeleton as an object of the registered type `Skeleton3D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `Skeleton3D` of `haylen.animation3d`. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle skeleton, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a skeleton that a script or C++ handed over as an object of the registered type `Skeleton3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a skeleton go, which its animators keep for as long as they play it.
    HaylenResult (*release)(void* self, HaylenHandle skeleton, HaylenError* error);
} HaylenAnimation3DSkeletons3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DClips3DTable`.
static const char HAYLEN_ANIMATION3D_CLIPS3D_SERVICE[] = "haylen.animation3d.Clips3D";

// The 3D clips that plugins make while the app runs, such as the take of a motion capture, the face that a voice drives or the step that a motion matcher picks, and those of the files that the app loads. A clip holds the tracks that move the bones of a skeleton and the properties of nodes over time, with named events, and it stays as it was made, so many animators share it. It lives until it is released or its owner ends, and for as long as an animator or a script holds it.
typedef struct HaylenAnimation3DClips3DTable {
    // Makes a clip of its tracks and events. Fails with `invalid` and a sentence that names the track for keys that do not fit its type, two tracks of one property of a target, an event without a name and a duration shorter than a track.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation3DClips3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns a clip as an object of the registered type `Clip3D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `Clip3D` of `haylen.animation3d`. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle clip, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a clip that a script or C++ handed over as an object of the registered type `Clip3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a clip go, which its animators keep for as long as they hold it.
    HaylenResult (*release)(void* self, HaylenHandle clip, HaylenError* error);
} HaylenAnimation3DClips3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DTimelines3DTable`.
static const char HAYLEN_ANIMATION3D_TIMELINES3D_SERVICE[] = "haylen.animation3d.Timelines3D";

// The timelines of cinema scenes that plugins make while the app runs, such as those of an editor of cutscenes or of a player of another format, and those of the files that the app loads, whose content plugins read. A timeline holds the clips that the animators of nodes show, the cuts between cameras, the sounds, the events and the keys of properties over the time of the scene, checked once, and any number of players share it. It lives until it is released or its owner ends, and for as long as a player or a script holds it.
typedef struct HaylenAnimation3DTimelines3DTable {
    // Makes a timeline. Fails with `invalid` for a text that is no JSON and for a part that a timeline cannot hold, with the sentence that names it.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation3DTimelines3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Replaces the whole content of a timeline, as an editor does after each change, whose players go on with the new one at the time they reached. Fails with `invalid` as `create` does and for a content that a player of the timeline cannot play on its nodes, which leaves the timeline and its players as they were.
    HaylenResult (*replace)(void* self, HaylenHandle timeline, const HaylenAnimation3DTimelines3DOptions* options, HaylenError* error);
    // Returns what a timeline is, whose texts are valid until the timeline changes.
    HaylenResult (*getInfo)(void* self, HaylenHandle timeline, HaylenAnimation3DTimelines3DInfo* result, HaylenError* error);
    // Hands over the clips of a timeline, those of one node after one another in the order of their starts.
    HaylenResult (*getClips)(void* self, HaylenHandle timeline, HaylenSink clips, HaylenError* error);
    // Hands over the cuts of a timeline in the order of their times.
    HaylenResult (*getCameras)(void* self, HaylenHandle timeline, HaylenSink cameras, HaylenError* error);
    // Hands over the sounds of a timeline in the order of their starts.
    HaylenResult (*getSounds)(void* self, HaylenHandle timeline, HaylenSink sounds, HaylenError* error);
    // Hands over the events of a timeline in the order of their times.
    HaylenResult (*getEvents)(void* self, HaylenHandle timeline, HaylenSink events, HaylenError* error);
    // Hands over the properties that a timeline moves, whose places in this order `getKeys` takes.
    HaylenResult (*getProperties)(void* self, HaylenHandle timeline, HaylenSink properties, HaylenError* error);
    // Hands over the keys of a property of a timeline in the order of their times. Fails with `invalid` for a property that the timeline lacks.
    HaylenResult (*getKeys)(void* self, HaylenHandle timeline, uint32_t property, HaylenSink keys, HaylenError* error);
    // Returns a timeline as an object of the registered type `Timeline3D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `Timeline3D` of `haylen.animation3d`. An asset type of a plugin whose `value` is `Timeline3D` hands it out too. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle timeline, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a timeline that a script, C++ or `haylen.assets.Assets` handed over as an object of the registered type `Timeline3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a timeline go, which its players keep for as long as they play it.
    HaylenResult (*release)(void* self, HaylenHandle timeline, HaylenError* error);
} HaylenAnimation3DTimelines3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAnimation3DTimelinePlayers3DTable`.
static const char HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_SERVICE[] = "haylen.animation3d.TimelinePlayers3D";

// The players of timelines, each of which plays one timeline on the nodes under a root: it shows the clips of the animators, moves the properties, plays the sounds, tells the camera of the moment and reports the events. A player moves only when `update` moves it, once in each update of the game. It lives until it is released or its owner ends, and for as long as a script holds it.
typedef struct HaylenAnimation3DTimelinePlayers3DTable {
    // Makes a player and shows the timeline at its time. Fails with `invalid` for a time outside the timeline and for a node, an animator, a clip, a component or a property that the timeline names and the nodes under the root lack, with the sentence that names it.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAnimation3DTimelinePlayers3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Plays on from the time it holds, or from the start once a timeline that plays once ended.
    HaylenResult (*play)(void* self, HaylenHandle player, HaylenError* error);
    // Holds the time and stops the sounds, which go on from the matching moment after the next `play`.
    HaylenResult (*pause)(void* self, HaylenHandle player, HaylenError* error);
    // Pauses and moves to the start, or to the end while the speed is negative.
    HaylenResult (*stop)(void* self, HaylenHandle player, HaylenError* error);
    // Shows the timeline at a time at once, without the events between, as the scrub of an editor does. Fails with `invalid` for a time outside the timeline.
    HaylenResult (*setTime)(void* self, HaylenHandle player, float time, HaylenError* error);
    // Sets how fast a player plays. Fails with `invalid` for a speed that is not finite.
    HaylenResult (*setSpeed)(void* self, HaylenHandle player, float speed, HaylenError* error);
    // Sets what a player does at the ends of the timeline.
    HaylenResult (*setLoop)(void* self, HaylenHandle player, uint32_t loop, HaylenError* error);
    // Moves a player by the seconds times its speed unless it is paused, shows the timeline and reports what it passed. Fails with `invalid` for seconds below 0 or that are not finite, and with `failed` for a listener that fails, for a node that is gone and for a listener that updates the player that called it.
    HaylenResult (*update)(void* self, HaylenHandle player, float deltaSeconds, HaylenError* error);
    // Returns where a player stands, whose text is valid until the timeline changes.
    HaylenResult (*getState)(void* self, HaylenHandle player, HaylenAnimation3DTimelinePlayers3DState* result, HaylenError* error);
    // Calls a listener on every event of a kind of a player, inside the call that moves it, until the player is gone or the owner ends. An error of the listener reaches the caller that moves the player.
    HaylenResult (*listen)(void* self, HaylenHandle player, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Returns a player as an object of the registered type `TimelinePlayer3D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `TimelinePlayer3D` of `haylen.animation3d`. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle player, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a player that a script or C++ handed over as an object of the registered type `TimelinePlayer3D`, which both sides then share, such as the player of a cutscene that a plugin scrubs. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a player go, whose nodes stay as it left them.
    HaylenResult (*release)(void* self, HaylenHandle player, HaylenError* error);
} HaylenAnimation3DTimelinePlayers3DTable;

#ifdef __cplusplus
}
#endif
