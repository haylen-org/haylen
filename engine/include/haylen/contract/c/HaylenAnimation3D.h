// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `734576fe619b2092f1bd89fe6aca4aab92fc716ce82f06eff27ed91298636636`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenXr.h"

#ifdef __cplusplus
extern "C" {
#endif

// The animation of 3D, which the built-in plugin `haylen.animation3d` provides, with the kinds of skeleton modifiers that plugins add by name: each one moves the bones of the characters after their clips, such as a solver of inverse kinematics, a simulation of cloth and hair over bones or the poses of a motion capture.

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
    HaylenResult (*bind)(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error);
    // Moves the bones of the pose for one update.
    HaylenResult (*apply)(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error);
    // Tells whether a modifier goes on moving the pose while neither the clips nor its target move, as a spring that swings on, so an app that draws only what changed draws its next frame.
    bool (*isMoving)(void* self, uint64_t modifier);
    // Forgets what a modifier kept from the updates before, so its next update starts from the pose as it is, as after a character jumps to another place.
    HaylenResult (*reset)(void* self, uint64_t modifier, HaylenError* error);
    // Writes the values that a modifier keeps between updates, which the saved states of the animator hold, such as those that a game with rollback goes back to. A modifier that keeps nothing writes none.
    HaylenResult (*save)(void* self, uint64_t modifier, HaylenSink values, HaylenError* error);
    // Takes back the values that `save` wrote. Fails with `invalid` for values that a modifier of other bones wrote.
    HaylenResult (*restore)(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error);
    // Moves the points of the world that a modifier keeps, such as those of a swinging chain, to an origin moved by the offset, so each one becomes smaller by it, as the origin of a tree of 3D nodes moves.
    HaylenResult (*shiftOrigin)(void* self, uint64_t modifier, HaylenDVec3 offset, HaylenError* error);
    // Lets go of a modifier that no animator and no script holds anymore. The kind lets go of the modifiers that are left itself once it was removed.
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

#ifdef __cplusplus
}
#endif
