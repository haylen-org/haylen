#pragma once

#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service of the theater of C.
static const char TEST_CURTAINS_SERVICE[] = "test.Curtains";

// The frames that a show takes to load.
enum { TEST_CURTAINS_STEPS = 8 };

// What the theater of C did: the handle of its last show, how often the transition of a show finished, the frames in which the curtain drew the show that leaves and the show that comes, the last progress that its poster heard, the frames that drew the poster, and the transitions and posters that the engine still holds.
typedef struct TestCurtainsRecord {
    HaylenHandle show;
    uint32_t finished;
    uint32_t leaving;
    uint32_t coming;
    float progress;
    uint32_t posters;
    uint32_t held;
} TestCurtainsRecord;

// The theater of C: `open` puts a show on the stack behind a curtain that falls and rises over the seconds, with a poster while the show loads, and `tell` hands out the record.
typedef struct TestCurtainsTable {
    HaylenResult (*open)(void* self, float seconds, HaylenError* error);
    const TestCurtainsRecord* (*tell)(void* self);
} TestCurtainsTable;

// The entry of the plugin `c-curtains`, a plugin of the engine written in C11 whose type of scene loads over several frames, whose transition draws the scenes itself and whose loading view shows the progress, through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_curtains(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
