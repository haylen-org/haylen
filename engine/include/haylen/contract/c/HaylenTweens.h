// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `aff845a9d27d4b50cb6ee1ca8870a2c980d1ce5f28308ab57a0b504a2c891510`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

#ifdef __cplusplus
extern "C" {
#endif

// The tweens of the engine, which the built-in plugin `haylen.tweens` provides: animations of the properties that types of the type registry mark with `animate`, on scaled or real time and by the process mode that decides how each one behaves while the game is paused, with the easing curves that plugins add by name.

// How a tween plays its repeats.
enum HaylenTweensLoopMode { HAYLEN_TWEENS_LOOP_MODE_RESTART = 0, HAYLEN_TWEENS_LOOP_MODE_PING_PONG = 1, HAYLEN_TWEENS_LOOP_MODE_INCREMENTAL = 2 };

// The clock that advances a tween.
enum HaylenTweensTweenTimeSource { HAYLEN_TWEENS_TWEEN_TIME_SOURCE_SCALED = 0, HAYLEN_TWEENS_TWEEN_TIME_SOURCE_UNSCALED = 1, HAYLEN_TWEENS_TWEEN_TIME_SOURCE_FIXED_STEP = 2 };

// How tweens move to their end at once.
typedef struct HaylenTweensTweensCompletion {
    HaylenStruct header;
    bool withCallbacks;
} HaylenTweensTweensCompletion;

// The id of the type of `HaylenTweensTweensCompletion`, the hash of `haylen.tweens.Tweens.Completion`.
static const uint64_t HAYLEN_TWEENS_TWEENS_COMPLETION_TYPE = 0x28422942278F4838ULL;

// What the callback of a tween receives once the tween ends.
typedef struct HaylenTweensTweensFinished {
    HaylenStruct header;
    HaylenHandle tween;
    bool completed;
} HaylenTweensTweensFinished;

// The id of the type of `HaylenTweensTweensFinished`, the hash of `haylen.tweens.Tweens.Finished`.
static const uint64_t HAYLEN_TWEENS_TWEENS_FINISHED_TYPE = 0xFB706F7553657B34ULL;

// Where a tween is and how it plays.
typedef struct HaylenTweensTweensState {
    HaylenStruct header;
    double time;
    float progress;
    float duration;
    float timeScale;
    bool paused;
    bool reversed;
} HaylenTweensTweensState;

// The id of the type of `HaylenTweensTweensState`, the hash of `haylen.tweens.Tweens.State`.
static const uint64_t HAYLEN_TWEENS_TWEENS_STATE_TYPE = 0xD818A95CFBD2E1C7ULL;

// How a tween plays.
typedef struct HaylenTweensTweensOptions {
    HaylenStruct header;
    HaylenVariant from;
    HaylenVariant to;
    float duration;
    double delay;
    HaylenString ease;
    HaylenString interpolator;
    HaylenString motion;
    HaylenVariant motionParameters;
    int32_t repeatCount;
    float repeatDelay;
    uint32_t loopMode;
    uint32_t processMode;
    HaylenObject parent;
    bool unscaled;
    HaylenString tag;
    HaylenOwner target;
    HaylenOwner owner;
} HaylenTweensTweensOptions;

// The id of the type of `HaylenTweensTweensOptions`, the hash of `haylen.tweens.Tweens.Options`.
static const uint64_t HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE = 0x4A9653D232E9A84CULL;

// A tween that its maker built whole and that a service of tweens plays, such as a tween of scripts with its tracks, its timeline and its callbacks. The service decides when it advances by its time source, its process mode, the time scale of its tag and the reduced motion of the system.
typedef struct HaylenTweensTweenTable {
    // Returns the tag of the tween, or an empty text for none.
    HaylenString (*getTag)(void* self);
    // Returns the mode that the tween follows now, where `inherit` counts as `pausable`.
    uint32_t (*getProcessMode)(void* self);
    // Returns the clock that advances the tween.
    uint32_t (*getTimeSource)(void* self);
    // Returns what the tween does while the system asks for reduced motion.
    uint32_t (*getMotionReduction)(void* self);
    // Tells whether the tween plays, which it does not while it is paused or once it ended.
    bool (*isPlaying)(void* self);
    // Tells whether the tween has not ended, or has ended and stays to play again.
    bool (*isAlive)(void* self);
    // Tells whether the owner of the tween ended, which cancels the tween before it advances again.
    bool (*isOwnerEnded)(void* self);
    // Advances the tween by the seconds, which the service scaled already. A callback of the tween that fails fails the call.
    HaylenResult (*advance)(void* self, float seconds, HaylenError* error);
    // Moves the tween to its end at once. A callback of the tween that fails as it hears the end fails the call.
    HaylenResult (*complete)(void* self, bool withCallbacks, HaylenError* error);
    // Cancels the tween where it is. A callback of the tween that fails as it hears the end fails the call.
    HaylenResult (*cancel)(void* self, HaylenError* error);
    // Pauses the tween where it is.
    void (*pause)(void* self);
    // Lets the paused tween run again from where it stood.
    void (*resume)(void* self);
    // Lets go of the tween, which its service calls once the tween ended.
    void (*release)(void* self);
} HaylenTweensTweenTable;

// An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
typedef struct HaylenTweensEasingTable {
    // Eases the progress.
    float (*apply)(void* self, float progress);
} HaylenTweensEasingTable;

// A blend of the start and the end of a value that a plugin adds by name, such as colors in a color space of its own or a value of a type of the plugin, which a tween names in `interpolator` in place of the blend of the kind of the value.
typedef struct HaylenTweensInterpolatorTable {
    // Blends the start and the end of the value at the eased progress.
    HaylenResult (*interpolate)(void* self, HaylenVariant from, HaylenVariant to, float progress, HaylenVariant* result, HaylenError* error);
} HaylenTweensInterpolatorTable;

// A shape that one value of a tween follows from its start to its end instead of a straight line, such as a wobble or a path of the plugin, which its factory makes for each value that a tween animates. The tween releases it once it ends.
typedef struct HaylenTweensMotionTable {
    // Computes the value at the eased progress.
    HaylenResult (*evaluate)(void* self, HaylenVariant from, HaylenVariant to, float progress, HaylenVariant* result, HaylenError* error);
    // Measures how far the value travels, which a tween that moves at a speed divides by its speed.
    HaylenResult (*getDistance)(void* self, HaylenVariant from, HaylenVariant to, float* result, HaylenError* error);
    // Lets go of the motion.
    void (*release)(void* self);
} HaylenTweensMotionTable;

// Makes the motions of one kind that a plugin adds by name, which a tween names in `motion` with the parameters of `motionParameters`.
typedef struct HaylenTweensMotionFactoryTable {
    // Makes the motion of one value of a tween.
    HaylenResult (*make)(void* self, HaylenVariant parameters, HaylenObject* result, HaylenError* error);
} HaylenTweensMotionFactoryTable;

// The values that a tween writes on one target of a plugin, such as the fields of an object of its own, which `animateTrack` of `haylen.tweens.Tweens` plays with the timing, the easing and the callbacks of a tween. The service releases it once the tween ended.
typedef struct HaylenTweensTweenTrackTable {
    // Reads the start and the end of every value from the target, once, when the tween first renders.
    HaylenResult (*begin)(void* self, HaylenError* error);
    // Writes the values at the eased progress.
    HaylenResult (*render)(void* self, float progress, int32_t loops, HaylenError* error);
    // Whether the target still takes values, which cancels the tween before it writes again once it answers false.
    // The pointer may be null. The tween runs to its end whatever happens to its target.
    bool (*isAlive)(void* self);
    // The longest distance that a value of the track travels, which only a tween that moves at a speed asks and divides by its speed.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The track tells no distance, so its tween takes a duration and no speed."
    HaylenResult (*getDistance)(void* self, float* result, HaylenError* error);
    // Lets go of the track.
    void (*release)(void* self);
} HaylenTweensTweenTrackTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTweensTweensTable`.
static const char HAYLEN_TWEENS_TWEENS_SERVICE[] = "haylen.tweens.Tweens";

// The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
typedef struct HaylenTweensTweensTable {
    // Plays a tween of a property of an object from the value of `from` to the value of `to`. The callback is released on the frame thread once the tween ended.
    HaylenResult (*animate)(void* self, HaylenInstance object, HaylenString property, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error);
    // Plays a tween that writes its values through a track of the caller, with the timing, the easing and the callbacks of the options, whose `from`, `to`, `interpolator` and `motion` the track replaces and stay empty. The track and the callback are released on the frame thread once the tween ended.
    HaylenResult (*animateTrack)(void* self, HaylenObject track, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error);
    // Cancels a tween where it is, and its callback hears that it did not complete. A callback that fails as it hears the end fails the call.
    HaylenResult (*cancel)(void* self, HaylenHandle tween, HaylenError* error);
    // Moves a tween to its end at once, and its callback hears that it completed. A callback that fails as it hears the end fails the call. A tween that repeats forever has no end and plays on.
    HaylenResult (*complete)(void* self, HaylenHandle tween, HaylenError* error);
    // Pauses a tween where it is.
    HaylenResult (*pause)(void* self, HaylenHandle tween, HaylenError* error);
    // Lets a paused tween run again from where it stood.
    HaylenResult (*resume)(void* self, HaylenHandle tween, HaylenError* error);
    // Takes a tween back to its start, waits its delay again and plays it forward.
    HaylenResult (*restart)(void* self, HaylenHandle tween, HaylenError* error);
    // Plays a tween backwards from where it is. It completes at its start, and its callback hears it.
    HaylenResult (*reverse)(void* self, HaylenHandle tween, HaylenError* error);
    // Moves a tween to a time without any callback. A tween that repeats forever moves within its current loop.
    HaylenResult (*seek)(void* self, HaylenHandle tween, double seconds, HaylenError* error);
    // Moves a tween to a share of its whole length without any callback, or of its current loop when it repeats forever.
    HaylenResult (*setProgress)(void* self, HaylenHandle tween, float progress, HaylenError* error);
    // Scales the time of one tween, on top of the time scale of its tag.
    HaylenResult (*setTweenTimeScale)(void* self, HaylenHandle tween, float scale, HaylenError* error);
    // Tells where a tween is and how it plays.
    HaylenResult (*getState)(void* self, HaylenHandle tween, HaylenTweensTweensState* result, HaylenError* error);
    // Cancels every tween with the tag. A callback of a tween that fails as it hears the end fails the call.
    HaylenResult (*cancelTag)(void* self, HaylenString tag, HaylenError* error);
    // Plays a tween that the engine made whole, such as a tween of scripts with its tracks, its timeline and its callbacks. The tween starts in the next update. Fails with `unsupported` for a tween that a plugin implements itself, which animates through `animate` and `animateTrack`.
    HaylenResult (*play)(void* self, HaylenObject tween, HaylenHandle* result, HaylenError* error);
    // Makes a tween the only one that animates its fields, so every other tween gives up the same fields of the same targets and a tween left with nothing to animate is cancelled.
    HaylenResult (*overwrite)(void* self, HaylenHandle tween, HaylenError* error);
    // Moves every tween with the tag to its end at once. A callback of a tween that fails as it hears the end fails the call. A tween that repeats forever has no end and plays on.
    HaylenResult (*completeTag)(void* self, HaylenString tag, const HaylenTweensTweensCompletion* options, HaylenError* error);
    // Pauses every tween with the tag where it is.
    HaylenResult (*pauseTag)(void* self, HaylenString tag, HaylenError* error);
    // Lets every paused tween with the tag run again from where it stood.
    HaylenResult (*resumeTag)(void* self, HaylenString tag, HaylenError* error);
    // Cancels every tween. A callback of a tween that fails as it hears the end fails the call.
    HaylenResult (*cancelAll)(void* self, HaylenError* error);
    // Scales the time of every tween with the tag, including tweens that take the tag later.
    HaylenResult (*setTimeScale)(void* self, HaylenString tag, float scale, HaylenError* error);
    // Returns the time scale of a tag, which is 1 for a tag that no one scaled.
    float (*getTimeScale)(void* self, HaylenString tag);
    // Counts the tweens that play or wait to play, which the statistics of the engine show.
    uint32_t (*getCount)(void* self);
} HaylenTweensTweensTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTweensEasingsTable`.
static const char HAYLEN_TWEENS_EASINGS_SERVICE[] = "haylen.tweens.Easings";

// The easing curves that plugins add by name, which tweens and the transitions of scenes take next to the standard curves.
typedef struct HaylenTweensEasingsTable {
    // Adds an easing curve under an owner, whose end removes it. The name must differ from the standard curves and from every other curve.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject easing, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an easing curve. A tween that still eases with it fails as it advances, so the curve leaves once those tweens ended.
    HaylenResult (*remove)(void* self, HaylenHandle easing, HaylenError* error);
} HaylenTweensEasingsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTweensInterpolatorsTable`.
static const char HAYLEN_TWEENS_INTERPOLATORS_SERVICE[] = "haylen.tweens.Interpolators";

// The interpolators that plugins add by name, which a tween names in `interpolator` in place of the blend of the kind of its value.
typedef struct HaylenTweensInterpolatorsTable {
    // Adds an interpolator under an owner, whose end removes it. The name must differ from every other interpolator.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject interpolator, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an interpolator. A tween that still blends with it fails as it advances, so the interpolator leaves once those tweens ended.
    HaylenResult (*remove)(void* self, HaylenHandle interpolator, HaylenError* error);
} HaylenTweensInterpolatorsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTweensMotionsTable`.
static const char HAYLEN_TWEENS_MOTIONS_SERVICE[] = "haylen.tweens.Motions";

// The motions that plugins add by name, which a tween names in `motion` with its parameters, next to the motions of the engine, such as jumps, paths and shakes.
typedef struct HaylenTweensMotionsTable {
    // Adds the factory of a motion under an owner, whose end removes it. The name must differ from every other motion.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a motion. The tweens that follow it keep following it until they end.
    HaylenResult (*remove)(void* self, HaylenHandle factory, HaylenError* error);
} HaylenTweensMotionsTable;

#ifdef __cplusplus
}
#endif
