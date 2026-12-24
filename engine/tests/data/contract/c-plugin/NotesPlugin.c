#include "NotesPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the type of its values, the owner of its asset type and its counts.
typedef struct NotesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[4];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject assetTypes;
    HaylenObject dataViews;
    uint32_t noteType;
    HaylenOwner owner;
    uint32_t finalizes;
    uint32_t reloads;
    uint32_t releases;
} NotesState;

// One asset of the type, which holds its value.
typedef struct NotesAsset {
    TestNote note;
    NotesState* state;
} NotesAsset;

// The size of each range of a file that the type reads.
enum { NOTES_RANGE = 4 };

static HaylenString notesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static uint32_t notesGetFinalizes(void* self) {
    const NotesState* state = (const NotesState*)self;
    return state->finalizes;
}

static uint32_t notesGetReloads(void* self) {
    const NotesState* state = (const NotesState*)self;
    return state->reloads;
}

static uint32_t notesGetReleases(void* self) {
    const NotesState* state = (const NotesState*)self;
    return state->releases;
}

static void notesRetire(void* self) {
    const NotesState* state = (const NotesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// Counts the line breaks of a file, which it reads in ranges through a data view and releases.
static HaylenResult notesCount(const NotesState* state, HaylenObject file, int64_t* lines, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const uint64_t size = reader->getSize(file.self);
    varn_dataview* range = NULL;
    uint64_t offset = 0;
    HaylenResult result = views->allocate(state->dataViews.self, NOTES_RANGE, &range, error);
    *lines = 0;

    while (result == HAYLEN_RESULT_OK && offset < size) {
        uint64_t read = 0;
        HaylenBytes bytes = {0};
        result = reader->read(file.self, offset, range, &read, error);
        if (result == HAYLEN_RESULT_OK) {
            result = views->read(state->dataViews.self, range, &bytes, error);
        }

        if (result == HAYLEN_RESULT_OK) {
            const char* text = (const char*)bytes.data;
            for (uint64_t index = 0; index < read; ++index) {
                *lines += text[index] == '\n' ? 1 : 0;
            }

            offset += read;
        }
    }

    if (range != NULL) {
        views->release(state->dataViews.self, range, NULL);
    }

    reader->release(file.self);
    return result;
}

static HaylenResult noteListDependencies(void* self, HaylenSink dependencies, HaylenError* error) {
    (void)self;
    (void)dependencies;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult noteFinalize(void* self, HaylenError* error) {
    const NotesAsset* asset = (const NotesAsset*)self;
    (void)error;
    ++asset->state->finalizes;
    return HAYLEN_RESULT_OK;
}

static HaylenResult noteReload(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error) {
    NotesAsset* asset = (NotesAsset*)self;
    int64_t lines = 0;
    const HaylenResult result = notesCount(asset->state, file, &lines, error);
    (void)request;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    asset->note.lines = lines;
    ++asset->state->reloads;
    return HAYLEN_RESULT_OK;
}

static HaylenInstance noteGetValue(void* self) {
    NotesAsset* asset = (NotesAsset*)self;
    HaylenInstance value;
    value.type = asset->state->noteType;
    value.pointer = &asset->note;
    return value;
}

static void noteRelease(void* self) {
    NotesAsset* asset = (NotesAsset*)self;
    ++asset->state->releases;
    free(asset);
}

static void typeDescribe(void* self, HaylenAssetsTypeDescription* result) {
    (void)self;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = notesText("c-notes.note");
    result->reloads = true;
}

static void typeListExtensions(void* self, HaylenSink extensions) {
    HaylenAssetsTypeExtension extension;
    (void)self;
    memset(&extension, 0, sizeof extension);
    extension.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
    extension.text = notesText(".note");
    extensions.write(extensions.user, &extension);
}

static void typeListOptions(void* self, HaylenSink options) {
    (void)self;
    (void)options;
}

// Decodes on a thread of the task pool, so it touches nothing of the state but the services, which any thread calls.
static HaylenResult typeDecode(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error) {
    static const HaylenAssetsAssetTable noteTable = {noteListDependencies, noteFinalize, noteReload, noteGetValue, noteRelease};
    NotesState* state = (NotesState*)self;
    NotesAsset* asset = NULL;
    int64_t lines = 0;
    const HaylenResult counted = notesCount(state, file, &lines, error);
    (void)request;
    if (counted != HAYLEN_RESULT_OK) {
        return counted;
    }

    asset = (NotesAsset*)malloc(sizeof *asset);
    if (asset == NULL) {
        error->write(error->user, notesText("The note has no memory to load into."), notesText(""));
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    asset->note.lines = lines;
    asset->state = state;
    result->table = &noteTable;
    result->self = asset;
    return HAYLEN_RESULT_OK;
}

// The accessors of a note, which the engine calls with the note in `target`.
static HaylenResult noteRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    const TestNote* note = (const TestNote*)target.pointer;
    (void)self;
    (void)property;
    (void)error;
    memset(result, 0, sizeof *result);
    result->kind = HAYLEN_VARIANT_INTEGER;
    result->value.integer = note->lines;
    return HAYLEN_RESULT_OK;
}

static bool noteIsValid(void* self, HaylenInstance target) {
    (void)self;
    (void)target;
    return true;
}

// Registers the type of the values and adds the asset type under an owner of the plugin, which ends when the plugin stops or retires its type.
static HaylenResult notesStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreTypeAccessorsTable noteAccessors = {noteRead, NULL, NULL, noteIsValid};
    static const HaylenAssetsTypeTable typeTable = {typeDescribe, typeListExtensions, typeListOptions, typeDecode};
    NotesState* state = (NotesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenAssetsTypesTable* assetTypes = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenObject noteObject = {&noteAccessors, NULL};
    HaylenObject typeObject;
    HaylenCoreTypesProperty lines;
    HaylenCoreTypesDefinition note;
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&lines, 0, sizeof lines);
    lines.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    lines.name = notesText("lines");
    lines.kind = HAYLEN_CORE_TYPES_KIND_INTEGER;
    lines.access = HAYLEN_CORE_TYPES_ACCESS_READ_ONLY;
    lines.unit = notesText("");
    lines.range.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;
    memset(&note, 0, sizeof note);
    note.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    note.name = notesText("c-notes.Note");
    note.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    note.properties = &lines;
    note.propertiesCount = 1;
    result = types->add(state->types.self, &note, noteObject, &state->noteType, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    typeObject.table = &typeTable;
    typeObject.self = state;
    return assetTypes->add(state->assetTypes.self, typeObject, state->owner, &added, error);
}

static void notesStop(void* self) {
    const NotesState* state = (const NotesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// Ends the owner that a failed start left, and frees the state.
static void notesRelease(void* self) {
    NotesState* state = (NotesState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `notesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_notes(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestNotesTable table = {notesGetFinalizes, notesGetReloads, notesGetReleases, notesRetire};
    NotesState* state = (NotesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = notesText(TEST_NOTES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = notesText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = notesText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = notesText(HAYLEN_ASSETS_TYPES_SERVICE);
    state->requirements[2].resolved = &state->assetTypes;
    state->requirements[3].service = notesText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[3].resolved = &state->dataViews;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = notesText("c-notes");
    definition->name = notesText("Notes of C");
    definition->version = notesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 4;
    definition->self = state;
    definition->start = notesStart;
    definition->stop = notesStop;
    definition->release = notesRelease;
    return HAYLEN_RESULT_OK;
}
