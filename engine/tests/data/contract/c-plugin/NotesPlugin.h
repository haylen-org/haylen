#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the notes of C provide.
static const char TEST_NOTES_SERVICE[] = "test.Notes";

// The value of a note, an object of the type `c-notes.Note` with the read-only property `lines`, the count of the line breaks of its file.
typedef struct TestNote {
    int64_t lines;
} TestNote;

// The notes of C: how many of their assets the engine finalized, reloaded in place and released, and the end of the owner of their asset type `c-notes.note`, which removes the type.
typedef struct TestNotesTable {
    uint32_t (*getFinalizes)(void* self);
    uint32_t (*getReloads)(void* self);
    uint32_t (*getReleases)(void* self);
    void (*retire)(void* self);
} TestNotesTable;

// The entry of the plugin `c-notes`, a plugin of the engine written in C11 that adds the asset type `c-notes.note` of the files `.note` through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_notes(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
