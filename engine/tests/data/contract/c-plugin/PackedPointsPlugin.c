#include "PackedPointsPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGltf.h"

// What the plugin keeps for one engine, which its definition points to: the services that it requires and the owner of its extension.
typedef struct PointsState {
    HaylenServiceRequirement requirements[2];
    HaylenObject lifetimes;
    HaylenObject extensions;
    HaylenOwner owner;
} PointsState;

// The accessor of the positions of a primitive, which the sink of its attributes finds.
typedef struct PointsPositions {
    uint64_t accessor;
    bool found;
} PointsPositions;

static HaylenString pointsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static bool pointsEqual(HaylenString value, const char* text) {
    return value.size == strlen(text) && memcmp(value.data, text, value.size) == 0;
}

static HaylenResult pointsFail(HaylenError* error, const char* message) {
    error->write(error->user, pointsText(message), pointsText(""));
    return HAYLEN_RESULT_FAILED;
}

static const HaylenVariant* pointsField(const HaylenVariant* data, const char* key) {
    if (data->kind != HAYLEN_VARIANT_MAP) {
        return NULL;
    }

    for (size_t index = 0; index < data->value.map.count; ++index) {
        if (pointsEqual(data->value.map.keys[index], key)) {
            return &data->value.map.values[index];
        }
    }

    return NULL;
}

// Reads the text of a JSON pointer up to its next index and the index, such as the mesh of `/meshes/0/primitives/1`.
static bool pointsTakeIndex(HaylenString* pointer, const char* name, uint64_t* index) {
    const size_t length = strlen(name);
    size_t end = length;
    if (pointer->size <= length || memcmp(pointer->data, name, length) != 0) {
        return false;
    }

    *index = 0;
    while (end < pointer->size && pointer->data[end] >= '0' && pointer->data[end] <= '9') {
        *index = *index * 10 + (uint64_t)(pointer->data[end] - '0');
        ++end;
    }

    pointer->data += end;
    pointer->size -= end;
    return end > length;
}

static void pointsFindPositions(void* user, const void* item) {
    const HaylenGltfExtensionDocument3DAttribute* attribute = (const HaylenGltfExtensionDocument3DAttribute*)item;
    PointsPositions* positions = (PointsPositions*)user;
    if (pointsEqual(attribute->name, "POSITION")) {
        positions->accessor = attribute->accessor;
        positions->found = true;
    }
}

// Gives the accessor the packed bytes as floats, which the document copies.
static HaylenResult pointsUnpack(const HaylenGltfExtensionDocument3DTable* document, void* self, uint64_t accessor, HaylenBytes packed, float scale, HaylenError* error) {
    const int8_t* values = (const int8_t*)packed.data;
    const size_t bytes = packed.size * sizeof(float);
    float* points = (float*)malloc(bytes);
    HaylenBytes unpacked;
    uint64_t view = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (points == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    for (size_t index = 0; index < packed.size; ++index) {
        points[index] = (float)values[index] * scale;
    }

    unpacked.data = points;
    unpacked.size = bytes;
    result = document->addBufferView(self, unpacked, 0, &view, error);
    free(points);
    return result == HAYLEN_RESULT_OK ? document->setAccessorView(self, accessor, view, 0, error) : result;
}

// Several files read at once call it from several threads, so it touches nothing of the state.
static HaylenResult pointsRead(void* self, const HaylenGltfExtensionReader3DUse* use, HaylenObject document, HaylenError* error) {
    const HaylenGltfExtensionDocument3DTable* table = (const HaylenGltfExtensionDocument3DTable*)document.table;
    const HaylenVariant* view = pointsField(&use->data, "bufferView");
    const HaylenVariant* scale = pointsField(&use->data, "scale");
    HaylenString pointer = use->pointer;
    uint64_t mesh = 0;
    uint64_t primitive = 0;
    PointsPositions positions = {0, false};
    HaylenSink sink;
    HaylenBytes packed = {0};
    HaylenVariant count;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)self;

    if (view == NULL || view->kind != HAYLEN_VARIANT_INTEGER || scale == NULL || scale->kind != HAYLEN_VARIANT_NUMBER) {
        return pointsFail(error, "The packed points need a \"bufferView\" and a \"scale\".");
    }

    if (!pointsTakeIndex(&pointer, "/meshes/", &mesh) || !pointsTakeIndex(&pointer, "/primitives/", &primitive) || pointer.size != 0) {
        return pointsFail(error, "Only a primitive holds packed points.");
    }

    sink.write = pointsFindPositions;
    sink.user = &positions;
    result = table->listAttributes(document.self, mesh, primitive, sink, error);
    if (result == HAYLEN_RESULT_OK && !positions.found) {
        return pointsFail(error, "The primitive has no positions.");
    }

    if (result == HAYLEN_RESULT_OK) {
        result = table->getBytes(document.self, (uint64_t)view->value.integer, &packed, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = pointsUnpack(table, document.self, positions.accessor, packed, (float)scale->value.number, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&count, 0, sizeof count);
    count.kind = HAYLEN_VARIANT_INTEGER;
    count.value.integer = (int64_t)(packed.size / 3);
    return table->setData(document.self, count, error);
}

static HaylenResult pointsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenGltfExtensionReader3DTable readerTable = {pointsRead};
    PointsState* state = (PointsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenGltfExtensions3DTable* extensions = (const HaylenGltfExtensions3DTable*)state->extensions.table;
    const HaylenObject reader = {&readerTable, state};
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

    return extensions->add(state->extensions.self, pointsText("TEST_packed_points"), reader, state->owner, &added, error);
}

static void pointsStop(void* self) {
    const PointsState* state = (const PointsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void pointsRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_packed_points(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    PointsState* state = (PointsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = pointsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = pointsText(HAYLEN_GLTF_EXTENSIONS3D_SERVICE);
    state->requirements[1].resolved = &state->extensions;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = pointsText("c-packed-points");
    definition->name = pointsText("Packed points of C");
    definition->version = pointsText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->start = pointsStart;
    definition->stop = pointsStop;
    definition->release = pointsRelease;
    return HAYLEN_RESULT_OK;
}
