#include "PicturesPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenGraphics2D.h"

// The count of the pixels of the picture.
enum { PICTURES_COUNT = TEST_PICTURE_SIDE * TEST_PICTURE_SIDE };

// The services that the plugin requires.
enum { PICTURES_REQUIREMENTS = 8 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of everything that it makes, the texture, the target with the draw list that fills it, the colors it painted and the pixels of its last read.
typedef struct PicturesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PICTURES_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject events;
    HaylenObject textures;
    HaylenObject readbacks;
    HaylenObject targets;
    HaylenObject lists;
    HaylenObject canvases;
    HaylenOwner owner;
    HaylenHandle texture;
    HaylenHandle target;
    HaylenHandle list;
    uint32_t painted[PICTURES_COUNT];
    uint32_t pixels[PICTURES_COUNT];
    uint32_t reads;
    uint32_t restores;
} PicturesState;

static HaylenString picturesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenHandle picturesGetTexture(void* self) {
    const PicturesState* state = (const PicturesState*)self;
    return state->texture;
}

// Sends one region of the picture, whose rows start a whole row of the picture apart in the memory of the plugin.
static HaylenResult picturesSend(const PicturesState* state, uint32_t x, uint32_t y, uint32_t width, uint32_t height, HaylenError* error) {
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)state->textures.table;
    const uint32_t* first = state->painted + (size_t)y * TEST_PICTURE_SIDE + x;
    HaylenGraphicsTexturesUpdate update;
    memset(&update, 0, sizeof update);
    update.header.type = HAYLEN_GRAPHICS_TEXTURES_UPDATE_TYPE;
    update.x = x;
    update.y = y;
    update.width = width;
    update.height = height;
    update.rowBytes = TEST_PICTURE_SIDE * sizeof *first;
    update.pixels.data = first;
    update.pixels.size = ((size_t)(height - 1) * TEST_PICTURE_SIDE + width) * sizeof *first;
    return textures->update(state->textures.self, state->texture, &update, error);
}

static HaylenResult picturesPaint(void* self, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color, HaylenError* error) {
    PicturesState* state = (PicturesState*)self;
    for (uint32_t row = y; row < y + height; ++row) {
        for (uint32_t column = x; column < x + width; ++column) {
            state->painted[row * TEST_PICTURE_SIDE + column] = color;
        }
    }

    return picturesSend(state, x, y, width, height, error);
}

// Keeps the pixels of a read, which live only during the call.
static HaylenResult picturesReceive(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PicturesState* state = (PicturesState*)user;
    const HaylenGraphicsReadbacksPixels* read = (const HaylenGraphicsReadbacksPixels*)arguments;
    if (read->outcome != HAYLEN_GRAPHICS_READBACKS_OUTCOME_COMPLETED || read->pixels.size != sizeof state->pixels) {
        error->write(error->user, picturesText("The picture did not read back whole."), picturesText(""));
        return HAYLEN_RESULT_FAILED;
    }

    memcpy(state->pixels, read->pixels.data, sizeof state->pixels);
    ++state->reads;
    return HAYLEN_RESULT_OK;
}

static HaylenResult picturesRead(void* self, HaylenError* error) {
    PicturesState* state = (PicturesState*)self;
    const HaylenGraphicsReadbacksTable* readbacks = (const HaylenGraphicsReadbacksTable*)state->readbacks.table;
    const HaylenCallback receive = {picturesReceive, state, NULL};
    HaylenGraphicsReadbacksLayer layer;
    memset(&layer, 0, sizeof layer);
    layer.header.type = HAYLEN_GRAPHICS_READBACKS_LAYER_TYPE;
    return readbacks->readTexture(state->readbacks.self, state->texture, &layer, state->owner, receive, error);
}

// Records the left half of the picture and, beside it, two triangles of one color that end on the pixels of the target.
static HaylenResult picturesRecord(const PicturesState* state, HaylenError* error) {
    static const HaylenVec2 points[4] = {{2.0F, 0.0F}, {4.0F, 0.0F}, {4.0F, 4.0F}, {2.0F, 4.0F}};
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenRect half = {0.0F, 0.0F, 2.0F, 4.0F};
    const HaylenColor white = {1.0F, 1.0F, 1.0F, 1.0F};
    const HaylenColor green = {0.0F, 1.0F, 0.0F, 1.0F};
    HaylenGraphics2DDrawLists2DImage image;
    HaylenGraphics2DDrawLists2DMesh mesh;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&image, 0, sizeof image);
    image.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE;
    image.area = half;
    image.source = half;
    image.tint = white;
    result = lists->addImage(state->lists.self, state->list, state->texture, &image, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&mesh, 0, sizeof mesh);
    mesh.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_MESH_TYPE;
    mesh.points = points;
    mesh.pointsCount = 4;
    mesh.indices = indices;
    mesh.indicesCount = 6;
    mesh.tint = green;
    mesh.hardEdges = true;
    return lists->addMesh(state->lists.self, state->list, 0, &mesh, error);
}

// Draws the list, which stays recorded, into the target, which the app does while it draws a frame.
static HaylenResult picturesDrawTarget(void* self, HaylenError* error) {
    const PicturesState* state = (const PicturesState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    HaylenGraphics2DCanvases2DCanvas canvas;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&canvas, 0, sizeof canvas);
    canvas.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
    result = canvases->beginTarget(state->canvases.self, state->target, &canvas, error);
    return result == HAYLEN_RESULT_OK ? canvases->draw(state->canvases.self, state->list, error) : result;
}

static HaylenResult picturesReadTarget(void* self, HaylenError* error) {
    PicturesState* state = (PicturesState*)self;
    const HaylenGraphicsReadbacksTable* readbacks = (const HaylenGraphicsReadbacksTable*)state->readbacks.table;
    const HaylenCallback receive = {picturesReceive, state, NULL};
    return readbacks->readTarget(state->readbacks.self, state->target, HAYLEN_GRAPHICS_READBACKS_VALUES_BYTES, state->owner, receive, error);
}

static uint32_t picturesGetReads(void* self) {
    const PicturesState* state = (const PicturesState*)self;
    return state->reads;
}

static uint32_t picturesGetPixel(void* self, uint32_t x, uint32_t y) {
    const PicturesState* state = (const PicturesState*)self;
    return state->pixels[y * TEST_PICTURE_SIDE + x];
}

static uint32_t picturesGetRestores(void* self) {
    const PicturesState* state = (const PicturesState*)self;
    return state->restores;
}

static void picturesRetire(void* self) {
    const PicturesState* state = (const PicturesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// Paints the whole picture again when the GPU lost its pixels, since the engine keeps no copy of what a dynamic texture showed.
static HaylenResult picturesRestore(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PicturesState* state = (PicturesState*)user;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)state->textures.table;
    HaylenGraphicsTexturesDescription description;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)arguments;
    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_GRAPHICS_TEXTURES_DESCRIPTION_TYPE;
    result = textures->describe(state->textures.self, state->texture, &description, error);
    if (result != HAYLEN_RESULT_OK || !description.emptied) {
        return result;
    }

    ++state->restores;
    return picturesSend(state, 0, 0, TEST_PICTURE_SIDE, TEST_PICTURE_SIDE, error);
}

static HaylenResult picturesListen(PicturesState* state, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenCoreEventsTable* events = (const HaylenCoreEventsTable*)state->events.table;
    const HaylenCallback restore = {picturesRestore, state, NULL};
    HaylenCoreEventsListenOptions listen;
    uint32_t restored = 0;
    const HaylenResult found = types->find(state->types.self, picturesText("GraphicsRestored"), &restored, error);
    if (found != HAYLEN_RESULT_OK) {
        return found;
    }

    memset(&listen, 0, sizeof listen);
    listen.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    listen.owner = state->owner;
    listen.channel = picturesText("");
    return events->listen(state->events.self, restored, restore, &listen, error);
}

static HaylenResult picturesMakeTarget(PicturesState* state, HaylenError* error) {
    const HaylenGraphicsRenderTargetsTable* targets = (const HaylenGraphicsRenderTargetsTable*)state->targets.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    HaylenGraphicsRenderTargetsOptions options;
    HaylenGraphics2DDrawLists2DOptions recording;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_OPTIONS_TYPE;
    options.width = TEST_PICTURE_SIDE;
    options.height = TEST_PICTURE_SIDE;
    options.settings.header.type = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
    options.quietLoss = true;
    result = targets->create(state->targets.self, state->owner, &options, &state->target, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&recording, 0, sizeof recording);
    recording.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
    recording.capacity = 2;
    result = lists->create(state->lists.self, state->owner, &recording, &state->list, error);
    return result == HAYLEN_RESULT_OK ? picturesRecord(state, error) : result;
}

static HaylenResult picturesStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    PicturesState* state = (PicturesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)state->textures.table;
    HaylenCoreLifetimesOptions owner;
    HaylenGraphicsTexturesOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE;
    options.type = HAYLEN_GPU_TEXTURE_TYPE_FLAT;
    options.width = TEST_PICTURE_SIDE;
    options.height = TEST_PICTURE_SIDE;
    options.format = HAYLEN_GPU_PIXEL_FORMAT_RGBA8;
    options.usage = HAYLEN_GRAPHICS_TEXTURES_USAGE_DYNAMIC;
    options.settings.header.type = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
    options.settings.quietLoss = true;
    options.label = picturesText("Picture of C");
    result = textures->create(state->textures.self, state->owner, &options, &state->texture, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = picturesMakeTarget(state, error);
    return result == HAYLEN_RESULT_OK ? picturesListen(state, error) : result;
}

static void picturesStop(void* self) {
    picturesRetire(self);
}

// Ends the owner that a failed start left, and frees the state.
static void picturesRelease(void* self) {
    PicturesState* state = (PicturesState*)self;
    if (state->owner != 0) {
        picturesRetire(state);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `picturesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_pictures(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPicturesTable table = {picturesGetTexture, picturesPaint, picturesRead, picturesDrawTarget, picturesReadTarget, picturesGetReads, picturesGetPixel, picturesGetRestores, picturesRetire};
    PicturesState* state = (PicturesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = picturesText(TEST_PICTURES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = picturesText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = picturesText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = picturesText(HAYLEN_CORE_EVENTS_SERVICE);
    state->requirements[2].resolved = &state->events;
    state->requirements[3].service = picturesText(HAYLEN_GRAPHICS_TEXTURES_SERVICE);
    state->requirements[3].resolved = &state->textures;
    state->requirements[4].service = picturesText(HAYLEN_GRAPHICS_READBACKS_SERVICE);
    state->requirements[4].resolved = &state->readbacks;
    state->requirements[5].service = picturesText(HAYLEN_GRAPHICS_RENDER_TARGETS_SERVICE);
    state->requirements[5].resolved = &state->targets;
    state->requirements[6].service = picturesText(HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE);
    state->requirements[6].resolved = &state->lists;
    state->requirements[7].service = picturesText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[7].resolved = &state->canvases;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = picturesText("c-pictures");
    definition->name = picturesText("Pictures of C");
    definition->version = picturesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = PICTURES_REQUIREMENTS;
    definition->self = state;
    definition->start = picturesStart;
    definition->stop = picturesStop;
    definition->release = picturesRelease;
    return HAYLEN_RESULT_OK;
}
