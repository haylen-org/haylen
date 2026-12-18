// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `12ca5b864f4b632ffa824cf2d95781f227ad1b5a1fa5adca9f7ff3ba853033a2`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The scenes of the engine, which the built-in plugin `haylen.scenes` provides: the stack of the screens of the app, such as a menu or a level, which changes through one pipeline that loads the next scene, plays the transition and enters it, and the types of scenes that plugins add by name. The scenes on top hear the stages of the frame with the hooks named after them.

// How a change of the stack ended.
enum HaylenScenesOutcome { HAYLEN_SCENES_OUTCOME_COMPLETED = 0, HAYLEN_SCENES_OUTCOME_DROPPED = 1, HAYLEN_SCENES_OUTCOME_FAILED = 2 };

// How a change of the stack ended.
typedef struct HaylenScenesScenesEnded {
    HaylenStruct header;
    uint32_t outcome;
    HaylenString message;
} HaylenScenesScenesEnded;

// The id of the type of `HaylenScenesScenesEnded`, the hash of `haylen.scenes.Scenes.Ended`.
static const uint64_t HAYLEN_SCENES_SCENES_ENDED_TYPE = 0x21994ED19A7E54A0ULL;

// How a change of the stack plays.
typedef struct HaylenScenesScenesChange {
    HaylenStruct header;
    HaylenVariant parameters;
    HaylenString transition;
    float seconds;
    HaylenString easing;
    HaylenOwner owner;
    HaylenCallback ended;
} HaylenScenesScenesChange;

// The id of the type of `HaylenScenesScenesChange`, the hash of `haylen.scenes.Scenes.Change`.
static const uint64_t HAYLEN_SCENES_SCENES_CHANGE_TYPE = 0x4042CE9306221844ULL;

// A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads.
typedef struct HaylenScenesSceneTypeTable {
    // Loads what the scene needs before it enters, while the transition covers the screen or before an effect that shows both scenes starts. A failure fails the load, which the change reports.
    HaylenResult (*load)(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error);
    // The scene enters the stack with the parameters of the change.
    HaylenResult (*enter)(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error);
    // The scene leaves the stack.
    HaylenResult (*exit)(void* self, HaylenHandle scene, HaylenError* error);
    // Releases what the scene loaded. Every scene that started loading unloads once, also after a failed load, so it releases a partial load too.
    HaylenResult (*unload)(void* self, HaylenHandle scene, HaylenError* error);
    // Another scene covers the scene.
    HaylenResult (*pause)(void* self, HaylenHandle scene, HaylenError* error);
    // The scenes that covered the scene left.
    HaylenResult (*resume)(void* self, HaylenHandle scene, HaylenError* error);
    // Takes one fixed step while the scene runs on top.
    HaylenResult (*fixedUpdate)(void* self, HaylenHandle scene, float step, HaylenError* error);
    // Updates the scene once in each frame that updates the app while it runs on top.
    HaylenResult (*update)(void* self, HaylenHandle scene, float delta, HaylenError* error);
    // Updates the scene once more after the plugins updated in the stage `haylen.stage.lateUpdate`.
    HaylenResult (*lateUpdate)(void* self, HaylenHandle scene, float delta, HaylenError* error);
    // Draws the world of the scene in each view of the frame that shows it.
    HaylenResult (*render)(void* self, HaylenHandle scene, HaylenError* error);
    // Draws the interface of the scene in each view of the frame that shows it, after the world.
    HaylenResult (*ui)(void* self, HaylenHandle scene, HaylenError* error);
} HaylenScenesSceneTypeTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenScenesScenesTable`.
static const char HAYLEN_SCENES_SCENES_SERVICE[] = "haylen.scenes.Scenes";

// The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
typedef struct HaylenScenesScenesTable {
    // Loads a scene of a type and puts it on top of the stack, which covers the scene below.
    HaylenResult (*push)(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error);
    // Loads a scene of a type and puts it in place of the scene on top of the stack.
    HaylenResult (*replace)(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error);
    // Takes the scene on top off the stack, which uncovers the scene below.
    HaylenResult (*pop)(void* self, const HaylenScenesScenesChange* options, HaylenError* error);
    // Returns the owner that ends when the scene unloads, which owns the listeners, timers, tweens and jobs that the scene registers.
    HaylenResult (*getOwner)(void* self, HaylenHandle scene, HaylenOwner* result, HaylenError* error);
    // Counts the scenes of the stack.
    uint32_t (*getDepth)(void* self);
    // Tells whether a change of the stack plays.
    bool (*isTransitioning)(void* self);
} HaylenScenesScenesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenScenesSceneTypesTable`.
static const char HAYLEN_SCENES_SCENE_TYPES_SERVICE[] = "haylen.scenes.SceneTypes";

// The types of scenes that plugins add by name, which `Scenes.push` and `Scenes.replace` make scenes of.
typedef struct HaylenScenesSceneTypesTable {
    // Adds a type of scene under an owner, whose end removes it. The name starts with the id of the plugin and a dot, such as `maps.Overview`.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a type of scene. The scenes of the type that the stack holds keep their hooks until they unload.
    HaylenResult (*remove)(void* self, HaylenHandle type, HaylenError* error);
} HaylenScenesSceneTypesTable;

#ifdef __cplusplus
}
#endif
