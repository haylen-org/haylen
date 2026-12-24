// The command "haylen engine contract" generates this file from `engine/contract/timers.json`, and the digest of the rest of the file is `96b8bf81da9784137d99ee1bb946c819cf3ed8f9c78427f0050f7acecc168eae`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

#ifdef __cplusplus
extern "C" {
#endif

// The timers of the engine, which the built-in plugin `haylen.timers` provides: callbacks that run on the frame thread once a delay passed or at every interval, on scaled or real time, by the process mode that decides how each one behaves while the game is paused.

// What the callback of a timer receives each time it fires.
typedef struct HaylenTimersTimersFired {
    HaylenStruct header;
    HaylenHandle timer;
} HaylenTimersTimersFired;

// The id of the type of `HaylenTimersTimersFired`, the hash of `haylen.timers.Timers.Fired`.
static const uint64_t HAYLEN_TIMERS_TIMERS_FIRED_TYPE = 0xDC9561939DCCB1B6ULL;

// How a timer runs.
typedef struct HaylenTimersTimersOptions {
    HaylenStruct header;
    uint32_t processMode;
    HaylenObject parent;
    bool unscaled;
    int32_t count;
    HaylenOwner owner;
} HaylenTimersTimersOptions;

// The id of the type of `HaylenTimersTimersOptions`, the hash of `haylen.timers.Timers.Options`.
static const uint64_t HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE = 0xAD7D7191857E840CULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenTimersTimersTable`.
static const char HAYLEN_TIMERS_TIMERS_SERVICE[] = "haylen.timers.Timers";

// The timers of one engine, which fire in the stage `haylen.stage.update` before the plugins and the scenes update.
typedef struct HaylenTimersTimersTable {
    // Starts a timer that fires once after the seconds, or in the next update for seconds of 0 or less. The callback is released on the frame thread once the timer ended.
    HaylenResult (*after)(void* self, double seconds, HaylenCallback fired, const HaylenTimersTimersOptions* options, HaylenHandle* result, HaylenError* error);
    // Starts a timer that fires at every interval, as many times as the count of its options says. A timer fires at most a bounded number of times in one update and drops the intervals it still owes after that.
    HaylenResult (*every)(void* self, double seconds, HaylenCallback fired, const HaylenTimersTimersOptions* options, HaylenHandle* result, HaylenError* error);
    // Cancels a timer, which then never fires again.
    HaylenResult (*cancel)(void* self, HaylenHandle timer, HaylenError* error);
    // Pauses a timer where it is.
    HaylenResult (*pause)(void* self, HaylenHandle timer, HaylenError* error);
    // Lets a paused timer run again from where it stood.
    HaylenResult (*resume)(void* self, HaylenHandle timer, HaylenError* error);
    // Tells whether a timer can still fire, which it cannot once it was cancelled, its owner ended or it fired for the last time.
    bool (*isActive)(void* self, HaylenHandle timer);
    // Tells whether a timer is paused by `pause`, which a timer that ended never is.
    bool (*isPaused)(void* self, HaylenHandle timer);
    // Counts the timers that have not ended, which the statistics of the engine show.
    uint32_t (*getCount)(void* self);
} HaylenTimersTimersTable;

#ifdef __cplusplus
}
#endif
