#include "TilesPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The bytes of a file of a tile, a digit, a space and a digit, and the services that the plugin requires.
enum { TILES_BYTES = 3, TILES_REQUIREMENTS = 4 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of its types and its textures and the assets that the engine released.
typedef struct TilesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[TILES_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject assetTypes;
    HaylenObject dataViews;
    HaylenObject textures;
    HaylenOwner owner;
    uint32_t releases;
} TilesState;

// One asset of the type, whose texture the frame thread makes.
typedef struct TilesAsset {
    TilesState* state;
    uint32_t width;
    uint32_t height;
    HaylenHandle texture;
} TilesAsset;

static HaylenString tilesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult tileListDependencies(void* self, HaylenSink dependencies, HaylenError* error) {
    (void)self;
    (void)dependencies;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult tileFinalize(void* self, HaylenError* error) {
    TilesAsset* asset = (TilesAsset*)self;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)asset->state->textures.table;
    HaylenGraphicsTexturesOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE;
    options.type = HAYLEN_GPU_TEXTURE_TYPE_FLAT;
    options.width = asset->width;
    options.height = asset->height;
    options.format = HAYLEN_GPU_PIXEL_FORMAT_RGBA8;
    options.settings.header.type = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
    options.settings.quietLoss = true;
    return textures->create(asset->state->textures.self, asset->state->owner, &options, &asset->texture, error);
}

// The engine reloads the assets of a type that hands out one of its objects.
static HaylenResult tileReload(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    (void)self;
    (void)request;
    reader->release(file.self);
    error->write(error->user, tilesText("The tiles reload through the engine."), tilesText(""));
    return HAYLEN_RESULT_UNSUPPORTED;
}

static HaylenInstance tileGetValue(void* self) {
    const TilesAsset* asset = (const TilesAsset*)self;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)asset->state->textures.table;
    HaylenInstance value = {0, NULL};
    if (textures->getInstance(asset->state->textures.self, asset->texture, &value, NULL) != HAYLEN_RESULT_OK) {
        value.pointer = NULL;
    }

    return value;
}

// The engine lets the asset go on the frame thread, where the handle of its texture leaves too.
static void tileRelease(void* self) {
    TilesAsset* asset = (TilesAsset*)self;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)asset->state->textures.table;
    if (asset->texture != 0 && textures->release(asset->state->textures.self, asset->texture, NULL) == HAYLEN_RESULT_OK) {
        ++asset->state->releases;
    }

    free(asset);
}

static void typeDescribe(void* self, HaylenAssetsTypeDescription* result) {
    (void)self;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = tilesText("c-tiles.tile");
    result->value = tilesText("Texture");
}

static void replacementDescribe(void* self, HaylenAssetsTypeDescription* result) {
    typeDescribe(self, result);
    result->name = tilesText("texture");
}

static void typeListExtensions(void* self, HaylenSink extensions) {
    HaylenAssetsTypeExtension extension;
    (void)self;
    memset(&extension, 0, sizeof extension);
    extension.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
    extension.text = tilesText(".tile");
    extensions.write(extensions.user, &extension);
}

// A replacement without extensions loads the files of the type that it replaces.
static void replacementListExtensions(void* self, HaylenSink extensions) {
    (void)self;
    (void)extensions;
}

static void typeListOptions(void* self, HaylenSink options) {
    (void)self;
    (void)options;
}

// Reads the size of a tile through a data view and releases the file.
static HaylenResult tilesRead(const TilesState* state, HaylenObject file, uint32_t* width, uint32_t* height, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    varn_dataview* range = NULL;
    HaylenBytes bytes = {0};
    uint64_t read = 0;
    HaylenResult result = views->allocate(state->dataViews.self, TILES_BYTES, &range, error);
    if (result == HAYLEN_RESULT_OK) {
        result = reader->read(file.self, 0, range, &read, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, range, &bytes, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        const char* text = (const char*)bytes.data;
        const bool valid = read == TILES_BYTES && text[0] >= '1' && text[0] <= '9' && text[2] >= '1' && text[2] <= '9';
        *width = valid ? (uint32_t)(text[0] - '0') : 0;
        *height = valid ? (uint32_t)(text[2] - '0') : 0;
    }

    if (range != NULL) {
        views->release(state->dataViews.self, range, NULL);
    }

    reader->release(file.self);
    return result;
}

static HaylenResult typeDecode(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error) {
    static const HaylenAssetsAssetTable tileTable = {tileListDependencies, tileFinalize, tileReload, tileGetValue, tileRelease};
    TilesState* state = (TilesState*)self;
    TilesAsset* asset = NULL;
    uint32_t width = 0;
    uint32_t height = 0;
    const HaylenResult read = tilesRead(state, file, &width, &height, error);
    (void)request;
    if (read != HAYLEN_RESULT_OK) {
        return read;
    }

    if (width == 0) {
        error->write(error->user, tilesText("The file holds no size of a tile."), tilesText(""));
        return HAYLEN_RESULT_FAILED;
    }

    asset = (TilesAsset*)calloc(1, sizeof *asset);
    if (asset == NULL) {
        error->write(error->user, tilesText("The tile has no memory to load into."), tilesText(""));
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    asset->state = state;
    asset->width = width;
    asset->height = height;
    result->table = &tileTable;
    result->self = asset;
    return HAYLEN_RESULT_OK;
}

static uint32_t tilesGetReleases(void* self) {
    const TilesState* state = (const TilesState*)self;
    return state->releases;
}

static HaylenResult tilesReplaceTextures(void* self, HaylenError* error) {
    static const HaylenAssetsTypeTable replacementTable = {replacementDescribe, replacementListExtensions, typeListOptions, typeDecode};
    TilesState* state = (TilesState*)self;
    const HaylenAssetsTypesTable* assetTypes = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenObject replacement = {&replacementTable, state};
    HaylenHandle replaced = 0;
    return assetTypes->replace(state->assetTypes.self, replacement, state->owner, &replaced, error);
}

static void tilesRetire(void* self) {
    TilesState* state = (TilesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult tilesStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenAssetsTypeTable typeTable = {typeDescribe, typeListExtensions, typeListOptions, typeDecode};
    TilesState* state = (TilesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenAssetsTypesTable* assetTypes = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenObject type = {&typeTable, state};
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    return result == HAYLEN_RESULT_OK ? assetTypes->add(state->assetTypes.self, type, state->owner, &added, error) : result;
}

static void tilesRelease(void* self) {
    tilesRetire(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `tilesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiles(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestTilesTable table = {tilesGetReleases, tilesReplaceTextures, tilesRetire};
    TilesState* state = (TilesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = tilesText(TEST_TILES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = tilesText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = tilesText(HAYLEN_ASSETS_TYPES_SERVICE);
    state->requirements[1].resolved = &state->assetTypes;
    state->requirements[2].service = tilesText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[2].resolved = &state->dataViews;
    state->requirements[3].service = tilesText(HAYLEN_GRAPHICS_TEXTURES_SERVICE);
    state->requirements[3].resolved = &state->textures;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = tilesText("c-tiles");
    definition->name = tilesText("Tiles of C");
    definition->version = tilesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = TILES_REQUIREMENTS;
    definition->self = state;
    definition->start = tilesStart;
    definition->stop = tilesRetire;
    definition->release = tilesRelease;
    return HAYLEN_RESULT_OK;
}
