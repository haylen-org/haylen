// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `a0695e18548d8304ddb5f09949d98e868743a395920f8ac28b41c5f7b4fe56c4`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

#ifdef __cplusplus
extern "C" {
#endif

// The tweens of the engine, which the built-in plugin `haylen.tweens` provides: animations of the properties that types of the type registry mark with `animate`, on scaled or real time and by the process mode that decides how each one behaves while the game is paused, with the easing curves that plugins add by name.

// How a tween plays its repeats.
enum HaylenTweensLoopMode { HAYLEN_TWEENS_LOOP_MODE_RESTART = 0, HAYLEN_TWEENS_LOOP_MODE_YOYO = 1, HAYLEN_TWEENS_LOOP_MODE_INCREMENTAL = 2 };

// What the callback of a tween receives once the tween ends.
typedef struct HaylenTweensTweensFinished {
    HaylenStruct header;
    HaylenHandle tween;
    bool completed;
} HaylenTweensTweensFinished;

// The id of the type of `HaylenTweensTweensFinished`, the hash of `haylen.tweens.Tweens.Finished`.
static const uint64_t HAYLEN_TWEENS_TWEENS_FINISHED_TYPE = 0xFB706F7553657B34ULL;

// How a tween plays.
typedef struct HaylenTweensTweensOptions {
    HaylenStruct header;
    HaylenVariant from;
    HaylenVariant to;
    float duration;
    float delay;
    HaylenString ease;
    int32_t repeatCount;
    uint32_t loopMode;
    uint32_t processMode;
    bool unscaled;
    HaylenString tag;
    HaylenOwner target;
    HaylenOwner owner;
} HaylenTweensTweensOptions;

// The id of the type of `HaylenTweensTweensOptions`, the hash of `haylen.tweens.Tweens.Options`.
static const uint64_t HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE = 0x4A9653D232E9A84CULL;

// An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
typedef struct HaylenTweensEasingTable {
    // Eases the progress.
    float (*apply)(void* self, float progress);
} HaylenTweensEasingTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTweensTweensTable`.
static const char HAYLEN_TWEENS_TWEENS_SERVICE[] = "haylen.tweens.Tweens";

// The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
typedef struct HaylenTweensTweensTable {
    // Plays a tween of a property of an object from the value of `from` to the value of `to`. The callback is released on the frame thread once the tween ended.
    HaylenResult (*animate)(void* self, HaylenInstance object, HaylenString property, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error);
    // Cancels a tween where it is, and its callback hears that it did not complete. A callback that fails as it hears the end fails the call.
    HaylenResult (*cancel)(void* self, HaylenHandle tween, HaylenError* error);
    // Moves a tween to its end at once, and its callback hears that it completed. A callback that fails as it hears the end fails the call.
    HaylenResult (*complete)(void* self, HaylenHandle tween, HaylenError* error);
    // Pauses a tween where it is.
    HaylenResult (*pause)(void* self, HaylenHandle tween, HaylenError* error);
    // Lets a paused tween run again from where it stood.
    HaylenResult (*resume)(void* self, HaylenHandle tween, HaylenError* error);
    // Cancels every tween with the tag. A callback of a tween that fails as it hears the end fails the call.
    HaylenResult (*cancelTag)(void* self, HaylenString tag, HaylenError* error);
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
    // Removes an easing curve. The tweens that ease with it keep easing with it until they end.
    HaylenResult (*remove)(void* self, HaylenHandle easing, HaylenError* error);
} HaylenTweensEasingsTable;

#ifdef __cplusplus
}
#endif
