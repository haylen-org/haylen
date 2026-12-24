#include "ConvertersPlugin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires and the owner of its converters.
typedef struct ConvertersState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[3];
    HaylenObject lifetimes;
    HaylenObject assetTypes;
    HaylenObject dataViews;
    HaylenOwner owner;
} ConvertersState;

// The largest source file that the converters read, the largest file that they write and the bytes of the header of a BMP file.
enum { CONVERTERS_SOURCE = 256, CONVERTERS_TARGET = 1024, CONVERTERS_BMP_HEADER = 54 };

static HaylenString convertersText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult convertersFail(HaylenError* error, const char* message) {
    error->write(error->user, convertersText(message), convertersText(""));
    return HAYLEN_RESULT_FAILED;
}

static void convertersPut32(uint8_t* target, uint32_t value) {
    for (uint32_t index = 0; index < 4; ++index) {
        target[index] = (uint8_t)(value >> (8U * index));
    }
}

static void convertersWrite(HaylenSink chunks, const uint8_t* data, size_t size) {
    HaylenAssetsConverterChunk chunk;
    memset(&chunk, 0, sizeof chunk);
    chunk.header.type = HAYLEN_ASSETS_CONVERTER_CHUNK_TYPE;
    chunk.data.data = data;
    chunk.data.size = size;
    chunks.write(chunks.user, &chunk);
}

// Reads a small source file as text through a data view and releases it.
static HaylenResult convertersRead(const ConvertersState* state, HaylenObject file, char* text, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    varn_dataview* range = NULL;
    HaylenBytes bytes = {0};
    uint64_t read = 0;
    HaylenResult result = views->allocate(state->dataViews.self, CONVERTERS_SOURCE - 1, &range, error);
    if (result == HAYLEN_RESULT_OK) {
        result = reader->read(file.self, 0, range, &read, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, range, &bytes, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        memcpy(text, bytes.data, (size_t)read);
        text[read] = '\0';
    }

    if (range != NULL) {
        views->release(state->dataViews.self, range, NULL);
    }

    reader->release(file.self);
    return result;
}

// Writes the rows of a `.dots` file, each as long as the first one, as an image of 24 bits, whose rows start at the bottom and end on four bytes.
static HaylenResult dotsConvert(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenSink chunks, HaylenError* error) {
    char text[CONVERTERS_SOURCE];
    uint8_t image[CONVERTERS_TARGET];
    const HaylenResult result = convertersRead((const ConvertersState*)self, file, text, error);
    size_t width = 0;
    size_t height = 0;
    size_t stride = 0;
    size_t size = 0;
    (void)request;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // A file that starts with a question mark converts into bytes that are no image.
    if (text[0] == '?') {
        convertersWrite(chunks, (const uint8_t*)text, strlen(text));
        return HAYLEN_RESULT_OK;
    }

    width = strcspn(text, "\n");
    height = width == 0 ? 0 : strlen(text) / (width + 1);
    stride = (width * 3 + 3) / 4 * 4;
    size = CONVERTERS_BMP_HEADER + stride * height;
    if (height == 0 || size > sizeof image) {
        return convertersFail(error, "The dots hold no rows or too many of them.");
    }

    memset(image, 0, sizeof image);
    image[0] = 'B';
    image[1] = 'M';
    convertersPut32(image + 2, (uint32_t)size);
    convertersPut32(image + 10, CONVERTERS_BMP_HEADER);
    convertersPut32(image + 14, 40);
    convertersPut32(image + 18, (uint32_t)width);
    convertersPut32(image + 22, (uint32_t)height);
    image[26] = 1;
    image[28] = 24;
    for (size_t row = 0; row < height; ++row) {
        for (size_t column = 0; column < width; ++column) {
            const uint8_t light = text[row * (width + 1) + column] == '#' ? 255 : 0;
            memset(image + CONVERTERS_BMP_HEADER + (height - 1 - row) * stride + column * 3, light, 3);
        }
    }

    // The header and the pixels go in two chunks, which the engine joins in their order.
    convertersWrite(chunks, image, CONVERTERS_BMP_HEADER);
    convertersWrite(chunks, image + CONVERTERS_BMP_HEADER, size - CONVERTERS_BMP_HEADER);
    return HAYLEN_RESULT_OK;
}

// Writes a GLB file of one triangle, whose points stay in the file that the source names, beside the source.
static HaylenResult shapeConvert(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenSink chunks, HaylenError* error) {
    static const char document[] = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],\"buffers\":[{\"byteLength\":36,\"uri\":\"%s\"}]}";
    char name[CONVERTERS_SOURCE];
    char json[CONVERTERS_TARGET];
    uint8_t head[20];
    int written = 0;
    size_t length = 0;
    const HaylenResult result = convertersRead((const ConvertersState*)self, file, name, error);
    (void)request;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    name[strcspn(name, "\n")] = '\0';
    written = snprintf(json, sizeof json, document, name);
    if (written < 0 || (size_t)written + 4 > sizeof json) {
        return convertersFail(error, "The shape names a file with too long a name.");
    }

    length = (size_t)written;
    while (length % 4 != 0) {
        json[length++] = ' ';
    }

    memcpy(head, "glTF", 4);
    convertersPut32(head + 4, 2);
    convertersPut32(head + 8, (uint32_t)(sizeof head + length));
    convertersPut32(head + 12, (uint32_t)length);
    memcpy(head + 16, "JSON", 4);
    convertersWrite(chunks, head, sizeof head);
    convertersWrite(chunks, (const uint8_t*)json, length);
    return HAYLEN_RESULT_OK;
}

static void convertersRetire(void* self) {
    ConvertersState* state = (ConvertersState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult convertersStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenAssetsConverterTable dotsTable = {dotsConvert};
    static const HaylenAssetsConverterTable shapeTable = {shapeConvert};
    ConvertersState* state = (ConvertersState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenAssetsTypesTable* assetTypes = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenString dots = convertersText(".dots");
    const HaylenString shape = convertersText(".shape");
    HaylenObject converter = {&dotsTable, state};
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = assetTypes->addConverter(state->assetTypes.self, convertersText("texture"), &dots, 1, converter, state->owner, &added, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    converter.table = &shapeTable;
    return assetTypes->addConverter(state->assetTypes.self, convertersText("model3d"), &shape, 1, converter, state->owner, &added, error);
}

static void convertersRelease(void* self) {
    convertersRetire(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `convertersRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_converters(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestConvertersTable table = {convertersRetire};
    ConvertersState* state = (ConvertersState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = convertersText(TEST_CONVERTERS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = convertersText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = convertersText(HAYLEN_ASSETS_TYPES_SERVICE);
    state->requirements[1].resolved = &state->assetTypes;
    state->requirements[2].service = convertersText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[2].resolved = &state->dataViews;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = convertersText("c-converters");
    definition->name = convertersText("Converters of C");
    definition->version = convertersText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 3;
    definition->self = state;
    definition->start = convertersStart;
    definition->stop = convertersRetire;
    definition->release = convertersRelease;
    return HAYLEN_RESULT_OK;
}
