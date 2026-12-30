// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `1d7cf96465d7eb7a3eef68a7ef0f58057997eed5b2025d9f9272999543273210`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"

#ifdef __cplusplus
extern "C" {
#endif

// The scenes of the engine, which the built-in plugin `haylen.scenes` provides: the stack of the screens of the app, such as a menu or a level, which changes through one pipeline that loads the next scene, plays the transition and enters it, and the types of scenes that plugins add by name. The scenes on top hear the stages of the frame with the hooks named after them.

// How a change of the stack ended.
enum HaylenScenesOutcome { HAYLEN_SCENES_OUTCOME_COMPLETED = 0, HAYLEN_SCENES_OUTCOME_DROPPED = 1, HAYLEN_SCENES_OUTCOME_FAILED = 2 };

// The direction that an effect of a transition moves in, such as the side that a slide leaves through.
enum HaylenScenesDirection { HAYLEN_SCENES_DIRECTION_LEFT = 0, HAYLEN_SCENES_DIRECTION_RIGHT = 1, HAYLEN_SCENES_DIRECTION_UP = 2, HAYLEN_SCENES_DIRECTION_DOWN = 3, HAYLEN_SCENES_DIRECTION_UP_LEFT = 4, HAYLEN_SCENES_DIRECTION_UP_RIGHT = 5, HAYLEN_SCENES_DIRECTION_DOWN_LEFT = 6, HAYLEN_SCENES_DIRECTION_DOWN_RIGHT = 7 };

// Where a scene is in the life that every scene passes through. A scene that unloaded can load again.
enum HaylenScenesState { HAYLEN_SCENES_STATE_CREATED = 0, HAYLEN_SCENES_STATE_LOADING = 1, HAYLEN_SCENES_STATE_LOADED = 2, HAYLEN_SCENES_STATE_ENTERING = 3, HAYLEN_SCENES_STATE_ACTIVE = 4, HAYLEN_SCENES_STATE_COVERED = 5, HAYLEN_SCENES_STATE_EXITING = 6, HAYLEN_SCENES_STATE_EXITED = 7, HAYLEN_SCENES_STATE_UNLOADED = 8 };

// One of the two images of a transition.
enum HaylenScenesTransitionImage { HAYLEN_SCENES_TRANSITION_IMAGE_OUTGOING = 0, HAYLEN_SCENES_TRANSITION_IMAGE_INCOMING = 1 };

// What a transition needs from the change that plays it.
typedef struct HaylenScenesTransitionNeeds {
    HaylenStruct header;
    float switchProgress;
    float exitProgress;
    bool depth;
    uint32_t depthFormat;
} HaylenScenesTransitionNeeds;

// The id of the type of `HaylenScenesTransitionNeeds`, the hash of `haylen.scenes.Transition.Needs`.
static const uint64_t HAYLEN_SCENES_TRANSITION_NEEDS_TYPE = 0x0B391192F8B7D6D3ULL;

// What a transition draws in one frame. The handles belong to the engine, stay the same while the images do and go stale once the transition is released.
typedef struct HaylenScenesTransitionFrames {
    HaylenStruct header;
    HaylenHandle outgoing;
    HaylenHandle incoming;
    float progress;
} HaylenScenesTransitionFrames;

// The id of the type of `HaylenScenesTransitionFrames`, the hash of `haylen.scenes.Transition.Frames`.
static const uint64_t HAYLEN_SCENES_TRANSITION_FRAMES_TYPE = 0x3D91349C294398C0ULL;

// How an image of a transition shows on the screen as a whole, which the native views of its scenes follow, since they lie over the images. The rectangles count in the size of the visible area of the screen, from 0 to 1, so an image that fills it lies at 0, 0 with the size 1, 1.
typedef struct HaylenScenesTransitionPlacement {
    HaylenStruct header;
    bool visible;
    HaylenRect area;
    HaylenRect shown;
    float opacity;
} HaylenScenesTransitionPlacement;

// The id of the type of `HaylenScenesTransitionPlacement`, the hash of `haylen.scenes.Transition.Placement`.
static const uint64_t HAYLEN_SCENES_TRANSITION_PLACEMENT_TYPE = 0xE55BCB4F954D3E75ULL;

// How far the load of the next scene is.
typedef struct HaylenScenesLoadingViewProgress {
    HaylenStruct header;
    float value;
    HaylenString message;
} HaylenScenesLoadingViewProgress;

// The id of the type of `HaylenScenesLoadingViewProgress`, the hash of `haylen.scenes.LoadingView.Progress`.
static const uint64_t HAYLEN_SCENES_LOADING_VIEW_PROGRESS_TYPE = 0xC97E49B8DBA7E5E1ULL;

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
    HaylenString ease;
    HaylenObject custom;
    bool inputDuringChange;
    uint32_t motionReduction;
    HaylenOwner owner;
    HaylenCallback ended;
} HaylenScenesScenesChange;

// The id of the type of `HaylenScenesScenesChange`, the hash of `haylen.scenes.Scenes.Change`.
static const uint64_t HAYLEN_SCENES_SCENES_CHANGE_TYPE = 0x4042CE9306221844ULL;

// How the next scene of a push or a replace loads, which a caller chains to its change. A change without it loads without a view, unloads a replaced scene before the load and fades no view.
typedef struct HaylenScenesScenesLoading {
    HaylenStruct header;
    HaylenObject view;
    float delay;
    float minTime;
    float fadeOut;
    bool unloadBeforeLoad;
} HaylenScenesScenesLoading;

// The id of the type of `HaylenScenesScenesLoading`, the hash of `haylen.scenes.Scenes.Loading`.
static const uint64_t HAYLEN_SCENES_SCENES_LOADING_TYPE = 0x94DA1CC996CBEAD0ULL;

// How an effect of a transition draws.
typedef struct HaylenScenesScenesEffectOptions {
    HaylenStruct header;
    uint32_t direction;
    HaylenColor color;
} HaylenScenesScenesEffectOptions;

// The id of the type of `HaylenScenesScenesEffectOptions`, the hash of `haylen.scenes.Scenes.EffectOptions`.
static const uint64_t HAYLEN_SCENES_SCENES_EFFECT_OPTIONS_TYPE = 0x1C91BDF98C12F9CDULL;

// What a scene is and how far its load is.
typedef struct HaylenScenesScenesDescription {
    HaylenStruct header;
    HaylenHandle scene;
    HaylenString name;
    uint32_t state;
    float progress;
    HaylenString message;
    bool takingInput;
} HaylenScenesScenesDescription;

// The id of the type of `HaylenScenesScenesDescription`, the hash of `haylen.scenes.Scenes.Description`.
static const uint64_t HAYLEN_SCENES_SCENES_DESCRIPTION_TYPE = 0x2004C7582A9D9D7EULL;

// One view of the frame.
typedef struct HaylenScenesViewsView {
    HaylenStruct header;
    uint32_t index;
    bool current;
    bool effect;
} HaylenScenesViewsView;

// The id of the type of `HaylenScenesViewsView`, the hash of `haylen.scenes.Views.View`.
static const uint64_t HAYLEN_SCENES_VIEWS_VIEW_TYPE = 0x2C36E2AC7A9F6762ULL;

// A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads.
typedef struct HaylenScenesSceneTypeTable {
    // Loads what the scene needs before it enters, while the transition covers the screen or before an effect that shows both scenes starts. It never blocks the frame: a load that takes longer starts its work, such as a job or a download, answers that it goes on and ends with `Scenes.completeLoad` or `Scenes.failLoad`. A failure fails the load, which the change reports.
    // The pointer may be null. The scene has nothing to load and enters at once.
    HaylenResult (*load)(void* self, HaylenHandle scene, HaylenVariant parameters, bool* result, HaylenError* error);
    // The scene enters the stack with the parameters of the change.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*enter)(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error);
    // The transition that brought the scene on top finished, and input reaches the scene again.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*enterTransitionFinished)(void* self, HaylenHandle scene, HaylenError* error);
    // The transition that takes the scene off the top of the screen starts.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*exitTransitionStarted)(void* self, HaylenHandle scene, HaylenError* error);
    // The scene leaves the stack.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*exit)(void* self, HaylenHandle scene, HaylenError* error);
    // Releases what the scene loaded. Every scene that started loading unloads once, also after a failed load, so it releases a partial load too.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*unload)(void* self, HaylenHandle scene, HaylenError* error);
    // Another scene covers the scene.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*covered)(void* self, HaylenHandle scene, HaylenError* error);
    // The scenes that covered the scene left.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*uncovered)(void* self, HaylenHandle scene, HaylenError* error);
    // The game pause, or its end, stops the scene by its process mode.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*paused)(void* self, HaylenHandle scene, HaylenError* error);
    // The end of the game pause, or its start, lets the scene run again by its process mode.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*unpaused)(void* self, HaylenHandle scene, HaylenError* error);
    // Takes one fixed step while the scene runs on top.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*fixedUpdate)(void* self, HaylenHandle scene, float step, HaylenError* error);
    // Updates the scene once in each frame that updates the app while it runs on top.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*update)(void* self, HaylenHandle scene, float delta, HaylenError* error);
    // Updates the scene once more after the plugins updated in the stage `haylen.stage.lateUpdate`.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*lateUpdate)(void* self, HaylenHandle scene, float delta, HaylenError* error);
    // Draws the world of the scene in each view of the frame that shows it.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*render)(void* self, HaylenHandle scene, HaylenError* error);
    // Draws the interface of the scene in each view of the frame that shows it, after the world.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*ui)(void* self, HaylenHandle scene, HaylenError* error);
    // Tells whether the scenes below the scene still draw, as under a pause menu. The engine asks in every frame.
    // The pointer may be null. The scene hides the scenes below it, which do not draw.
    HaylenResult (*isTransparent)(void* self, HaylenHandle scene, bool* result, HaylenError* error);
    // Tells when the scene runs in the game pause. The engine asks in every frame.
    // The pointer may be null. The scene takes the mode of the scene below it, so the game pause stops it where it stops that scene.
    HaylenResult (*getProcessMode)(void* self, HaylenHandle scene, uint32_t* result, HaylenError* error);
} HaylenScenesSceneTypeTable;

// A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine runs the scenes that the engine lends, those of scripts and those that `Scenes.makeScene` makes of the types that plugins add, and refuses any other with `unsupported`.
typedef struct HaylenScenesSceneTable {
    // Lets go of the scene, which the service calls once it took the scene or refused it.
    void (*release)(void* self);
} HaylenScenesSceneTable;

// A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of a plugin or of scripts. The service renders the scenes before and after the change into two images and asks the transition to draw them over the frame.
typedef struct HaylenScenesTransitionTable {
    // Tells what the transition needs, which the service asks once as it takes the transition.
    HaylenResult (*getNeeds)(void* self, HaylenScenesTransitionNeeds* result, HaylenError* error);
    // Eases the progress of the time that passed. A change that names the effect in `transition` takes the curve of its own `ease` instead.
    HaylenResult (*ease)(void* self, float progress, float* result, HaylenError* error);
    // Draws the transition over the frame, after every scene drew into its image, with the canvases or the passes of a renderer.
    HaylenResult (*render)(void* self, const HaylenScenesTransitionFrames* frames, HaylenError* error);
    // Lets go of the transition, which the service calls once it refused the transition or the change that plays it ended.
    void (*release)(void* self);
    // Tells how an image shows at a progress, which the engine asks in each frame of the transition in which a scene of the image shows a native view of the platform.
    // The pointer may be null. The native views of the scenes stay hidden until their scenes stand alone on the screen.
    HaylenResult (*getPlacement)(void* self, uint32_t image, float progress, HaylenScenesTransitionPlacement* result, HaylenError* error);
} HaylenScenesTransitionTable;

// A view that its maker built whole, which shows while the next scene of a change loads, such as a view of a plugin or of scripts. It runs on real time, so it animates while the game is paused, and draws over the covered screen or over the scenes that still show.
typedef struct HaylenScenesLoadingViewTable {
    // The view appears.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*enter)(void* self, HaylenError* error);
    // The view leaves, once the next scene loaded and the view faded out.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*exit)(void* self, HaylenError* error);
    // Updates the view once in each frame that shows it.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*update)(void* self, float delta, const HaylenScenesLoadingViewProgress* progress, HaylenError* error);
    // Draws the view.
    HaylenResult (*render)(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error);
    // Draws the interface of the view, after `render`.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*ui)(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error);
    // Lets go of the view, which the service calls once it refused the view or the change that shows it ended.
    void (*release)(void* self);
} HaylenScenesLoadingViewTable;

// Makes the effect of a transition that a change names, which a renderer or a plugin adds by name, such as the effects of the 2D renderer.
typedef struct HaylenScenesEffectFactoryTable {
    // Makes the effect for the options of a change as a transition, one of its own or one that the engine lends, whose easing curve the change replaces with its own.
    HaylenResult (*make)(void* self, const HaylenScenesScenesEffectOptions* options, HaylenObject* result, HaylenError* error);
} HaylenScenesEffectFactoryTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenScenesScenesTable`.
static const char HAYLEN_SCENES_SCENES_SERVICE[] = "haylen.scenes.Scenes";

// The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
typedef struct HaylenScenesScenesTable {
    // Loads a scene of a type and puts it on top of the stack, which covers the scene below.
    HaylenResult (*push)(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error);
    // Loads a scene of a type and puts it in place of the scene on top of the stack.
    HaylenResult (*replace)(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error);
    // Ends the load of a scene whose `load` answered that it goes on, so the scene enters. It fails with `invalid` for a scene whose load does not go on, and with `stale` once the change of the scene was dropped, which unloaded it.
    HaylenResult (*completeLoad)(void* self, HaylenHandle scene, HaylenError* error);
    // Fails the load of a scene whose `load` answered that it goes on, which the change reports. It fails with `invalid` for a scene whose load does not go on.
    HaylenResult (*failLoad)(void* self, HaylenHandle scene, HaylenString message, HaylenError* error);
    // Tells how far the load of a scene is, which its loading view shows. It fails with `invalid` for a scene that does not load.
    HaylenResult (*setLoadProgress)(void* self, HaylenHandle scene, float value, HaylenString message, HaylenError* error);
    // Takes the scene on top off the stack, which uncovers the scene below.
    HaylenResult (*pop)(void* self, const HaylenScenesScenesChange* options, HaylenError* error);
    // Returns the owner that ends when the scene unloads, which owns the listeners, timers, tweens and jobs that the scene registers.
    HaylenResult (*getOwner)(void* self, HaylenHandle scene, HaylenOwner* result, HaylenError* error);
    // Returns the key of the tree of the nodes of a dimension in the world of a scene, which the functions of `haylen.nodes.Trees` take. The world makes the tree the first time it is asked for, and it ends with the scene.
    HaylenResult (*getTree)(void* self, HaylenHandle scene, uint32_t dimension, uint64_t* result, HaylenError* error);
    // Counts the scenes of the stack.
    uint32_t (*getDepth)(void* self);
    // Tells whether a change of the stack plays.
    bool (*isTransitioning)(void* self);
    // Puts a scene that its maker built whole on top of the stack, which covers the scene below, and loads it first when it is not loaded or preloaded.
    HaylenResult (*pushScene)(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error);
    // Puts a scene that its maker built whole in place of the scene on top of the stack, and loads it first when it is not loaded or preloaded.
    HaylenResult (*replaceScene)(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error);
    // Makes a scene of a type without showing it, for the functions that take a scene, such as `preload`.
    HaylenResult (*makeScene)(void* self, HaylenString type, HaylenObject* result, HaylenError* error);
    // Lends a scene of a type by its handle, so the caller asks about a scene that it preloaded or puts it on the stack.
    HaylenResult (*lendScene)(void* self, HaylenHandle scene, HaylenObject* result, HaylenError* error);
    // Describes a scene, which stays with the caller.
    HaylenResult (*describe)(void* self, HaylenObject scene, HaylenScenesScenesDescription* result, HaylenError* error);
    // Takes scenes off the stack from the top down until the level of scenes remains, and uncovers the scene left on top. A stack with that many scenes or fewer stays as it is.
    HaylenResult (*popTo)(void* self, uint32_t level, const HaylenScenesScenesChange* options, HaylenError* error);
    // Starts loading a scene in the background, so a later push or replace of the scene takes it without loading it again. The callback of the options hears how the load ended.
    HaylenResult (*preload)(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error);
    // Unloads a preloaded scene that no change took, stopping its load when it still runs.
    HaylenResult (*cancelPreload)(void* self, HaylenObject scene, HaylenError* error);
    // Tells whether a scene is preloaded and no change took it yet.
    HaylenResult (*isPreloaded)(void* self, HaylenObject scene, bool* result, HaylenError* error);
    // Removes every scene at once, from the top down, together with the scenes still leaving, loading or preloaded, and drops the changes that wait.
    HaylenResult (*clear)(void* self, HaylenError* error);
    // Lends the scene at a position of the stack, counted from 0 at the bottom.
    HaylenResult (*getScene)(void* self, uint32_t index, HaylenObject* result, HaylenError* error);
    // Tells how much of the loading view of the change still shows, which falls from 1 to 0 while it fades out.
    float (*getLoadingViewOpacity)(void* self);
    // Makes the effect of a transition that a renderer or a plugin added by name, with the easing curve of a straight line.
    HaylenResult (*makeEffect)(void* self, HaylenString name, const HaylenScenesScenesEffectOptions* options, HaylenObject* result, HaylenError* error);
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

// The qualified name by which plugins provide and require the service whose table is `HaylenScenesEffectsTable`.
static const char HAYLEN_SCENES_EFFECTS_SERVICE[] = "haylen.scenes.Effects";

// The effects of transitions that renderers and plugins add by name, which a change names in `transition` and `makeEffect` of `haylen.scenes.Scenes` makes.
typedef struct HaylenScenesEffectsTable {
    // Adds a factory of an effect under its name and an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an effect.
    HaylenResult (*remove)(void* self, HaylenHandle factory, HaylenError* error);
} HaylenScenesEffectsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenScenesViewsTable`.
static const char HAYLEN_SCENES_VIEWS_SERVICE[] = "haylen.scenes.Views";

// The views that the frame of the engine renders, in order, each with the scenes that it shows and the image that it renders into, which the frame reads in every frame that draws and hands to the stages `haylen.stage.render` and `haylen.stage.ui` in the `view` of their context. The built-in plugin `haylen.scenes` provides it, and a plugin that runs the scenes of an app itself provides it in place of that plugin. Without a provider the frame renders one view, the current one, onto the screen.
typedef struct HaylenScenesViewsTable {
    // The number of views of the frame about to render.
    uint32_t (*getCount)(void* self);
    // Opens a view for the stages that run once for each view, with the image that it renders into when it renders into one, until `endView`.
    HaylenResult (*beginView)(void* self, uint32_t index, HaylenScenesViewsView* result, HaylenError* error);
    // Closes the view that `beginView` opened.
    HaylenResult (*endView)(void* self, uint32_t index, HaylenError* error);
} HaylenScenesViewsTable;

#ifdef __cplusplus
}
#endif
