#include "ScenePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The services that the plugin requires, the numbers of a place of `writeTransforms`, the most squares of a file and the pixels of the target.
enum { SCENE_REQUIREMENTS = 12, SCENE_PLACE = 7, SCENE_SQUARES = 9, SCENE_PIXELS = TEST_SCENE_SIDE * TEST_SCENE_SIDE };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of everything that it makes, the scene with the square and the model as its instances, the places that it writes and the pixels of its last read.
typedef struct SceneState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[SCENE_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject assetTypes;
    HaylenObject dataViews;
    HaylenObject textures;
    HaylenObject targets;
    HaylenObject readbacks;
    HaylenObject meshes;
    HaylenObject materials;
    HaylenObject models;
    HaylenObject worlds;
    HaylenObject cameras;
    HaylenObject views;
    HaylenOwner owner;
    HaylenHandle texture;
    HaylenHandle mesh;
    HaylenHandle material;
    HaylenHandle world;
    HaylenHandle camera;
    HaylenHandle target;
    HaylenHandle light;
    HaylenHandle instances[2];
    varn_dataview* places;
    uint32_t pixels[SCENE_PIXELS];
    uint32_t reads;
    uint32_t releases;
} SceneState;

// One asset of the type, whose model the frame thread makes.
typedef struct SceneAsset {
    SceneState* state;
    uint32_t squares;
    HaylenHandle model;
} SceneAsset;

static HaylenString sceneText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenMat4 scenePlace(float x, float y) {
    const HaylenMat4 place = {{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, x, y, 0.0F, 1.0F}};
    return place;
}

// A square of 0.8 meters around its middle that faces the camera.
static HaylenResult sceneMakeMesh(SceneState* state, HaylenError* error) {
    static const float positions[12] = {-0.4F, -0.4F, 0.0F, 0.4F, -0.4F, 0.0F, 0.4F, 0.4F, 0.0F, -0.4F, 0.4F, 0.0F};
    static const float normals[12] = {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    static const float places[8] = {0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F};
    static const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    const HaylenGraphics3DMeshes3DTable* meshes = (const HaylenGraphics3DMeshes3DTable*)state->meshes.table;
    HaylenGraphics3DMeshes3DAttribute attributes[3];
    HaylenGraphics3DMeshes3DOptions options;
    memset(attributes, 0, sizeof attributes);
    attributes[0].header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attributes[0].semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_POSITION;
    attributes[0].values.data = positions;
    attributes[0].values.size = sizeof positions;
    attributes[1].header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attributes[1].semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_NORMAL;
    attributes[1].values.data = normals;
    attributes[1].values.size = sizeof normals;
    attributes[2].header.type = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
    attributes[2].semantic = HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_UV0;
    attributes[2].values.data = places;
    attributes[2].values.size = sizeof places;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE;
    options.vertexCount = 4;
    options.attributes = attributes;
    options.attributesCount = 3;
    options.indexType = HAYLEN_GPU_INDEX_TYPE_UINT16;
    options.indices.data = indices;
    options.indices.size = sizeof indices;
    options.label = sceneText("Square of C");
    return meshes->create(state->meshes.self, state->owner, &options, &state->mesh, error);
}

// The texture of one red pixel gives the material its color.
static HaylenResult sceneMakeMaterial(SceneState* state, HaylenError* error) {
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)state->textures.table;
    const HaylenGraphics3DMaterials3DTable* materials = (const HaylenGraphics3DMaterials3DTable*)state->materials.table;
    const HaylenColor red = {1.0F, 0.0F, 0.0F, 1.0F};
    HaylenGraphicsTexturesOptions pixel;
    HaylenGraphics3DMaterials3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&pixel, 0, sizeof pixel);
    pixel.header.type = HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE;
    pixel.type = HAYLEN_GPU_TEXTURE_TYPE_FLAT;
    pixel.width = 1;
    pixel.height = 1;
    pixel.format = HAYLEN_GPU_PIXEL_FORMAT_RGBA8;
    pixel.fill = red;
    pixel.settings.header.type = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
    result = textures->create(state->textures.self, state->owner, &pixel, &state->texture, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    materials->getDefaults(state->materials.self, &options);
    options.baseColorTexture.texture = state->texture;
    options.metallic = 0.0F;
    options.roughness = 1.0F;
    return materials->create(state->materials.self, state->owner, &options, &state->material, error);
}

static HaylenResult sceneAddLight(SceneState* state, HaylenError* error) {
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    const HaylenVec3 away = {0.0F, 0.0F, -1.0F};
    HaylenGraphics3DRenderWorlds3DLight light;
    worlds->getDefaultLight(state->worlds.self, &light);
    light.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_DIRECTIONAL;
    light.direction = away;
    light.intensity = 3.0F;
    return worlds->addLight(state->worlds.self, state->world, &light, state->owner, &state->light, error);
}

// The square and the model start out of the view, so only a move shows them.
static HaylenResult sceneMakeWorld(SceneState* state, HaylenError* error) {
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DRenderWorlds3DWorldOptions world;
    HaylenGraphics3DRenderWorlds3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&world, 0, sizeof world);
    world.header.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE;
    result = worlds->create(state->worlds.self, state->owner, &world, &state->world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    worlds->getDefaults(state->worlds.self, &options);
    options.materials = &state->material;
    options.materialsCount = 1;
    result = worlds->addMesh(state->worlds.self, state->world, state->mesh, scenePlace(8.0F, 0.0F), &options, state->owner, &state->instances[0], error);
    return result == HAYLEN_RESULT_OK ? sceneAddLight(state, error) : result;
}

// The camera stands two meters in front of the square and shows two meters of the world, black where nothing stands.
static HaylenResult sceneMakeView(SceneState* state, HaylenError* error) {
    const HaylenGraphics3DCameras3DTable* cameras = (const HaylenGraphics3DCameras3DTable*)state->cameras.table;
    const HaylenGraphicsRenderTargetsTable* targets = (const HaylenGraphicsRenderTargetsTable*)state->targets.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenVec3 position = {0.0F, 0.0F, 2.0F};
    const HaylenColor black = {0.0F, 0.0F, 0.0F, 1.0F};
    HaylenGraphics3DCameras3DOptions camera;
    HaylenGraphicsRenderTargetsOptions target;
    HaylenResult result = cameras->getDefaults(state->cameras.self, &camera, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    camera.position = position;
    camera.projection = HAYLEN_GRAPHICS3D_CAMERAS3D_PROJECTION_ORTHOGRAPHIC;
    camera.orthographicSize = 2.0F;
    camera.clear = HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_COLOR;
    camera.clearColor = black;
    camera.antialiasing = sceneText("");
    camera.toneMapping = sceneText("none");
    result = cameras->create(state->cameras.self, state->owner, &camera, &state->camera, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&target, 0, sizeof target);
    target.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_OPTIONS_TYPE;
    target.width = TEST_SCENE_SIDE;
    target.height = TEST_SCENE_SIDE;
    target.settings.header.type = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
    result = targets->create(state->targets.self, state->owner, &target, &state->target, error);
    return result == HAYLEN_RESULT_OK ? views->allocate(state->dataViews.self, sizeof(float) * SCENE_PLACE * 2, &state->places, error) : result;
}

static HaylenResult sceneAddModel(void* user, const HaylenStruct* arguments, HaylenError* error) {
    SceneState* state = (SceneState*)user;
    const HaylenGraphics3DModels3DDecoded* decoded = (const HaylenGraphics3DModels3DDecoded*)arguments;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DRenderWorlds3DOptions options;
    if (decoded->outcome != HAYLEN_GRAPHICS3D_MODELS3D_OUTCOME_COMPLETED) {
        error->write(error->user, decoded->message, sceneText(""));
        return HAYLEN_RESULT_FAILED;
    }

    worlds->getDefaults(state->worlds.self, &options);
    return worlds->addModel(state->worlds.self, state->world, decoded->model, scenePlace(8.0F, 0.0F), &options, state->owner, &state->instances[1], error);
}

static HaylenResult sceneDecodeModel(void* self, const char* file, size_t size, HaylenError* error) {
    SceneState* state = (SceneState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenGraphics3DModels3DTable* models = (const HaylenGraphics3DModels3DTable*)state->models.table;
    const HaylenCallback decoded = {sceneAddModel, state, NULL};
    const HaylenBytes bytes = {file, size};
    HaylenGraphics3DModels3DDecodeOptions options;
    varn_dataview* view = NULL;
    HaylenResult result = views->allocate(state->dataViews.self, size, &view, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MODELS3D_DECODE_OPTIONS_TYPE;
    options.name = sceneText("triangle.gltf");
    result = views->write(state->dataViews.self, view, 0, bytes, error);
    if (result == HAYLEN_RESULT_OK) {
        result = models->decode(state->models.self, view, &options, state->owner, decoded, error);
    }

    views->release(state->dataViews.self, view, NULL);
    return result;
}

static bool sceneHasModel(void* self) {
    const SceneState* state = (const SceneState*)self;
    return state->instances[1] != 0;
}

// Each place is a position and the quaternion of a rotation, here none.
static HaylenResult sceneMove(void* self, HaylenVec3 square, HaylenVec3 model, HaylenError* error) {
    const SceneState* state = (const SceneState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    const float places[SCENE_PLACE * 2] = {square.x, square.y, square.z, 0.0F, 0.0F, 0.0F, 1.0F, model.x, model.y, model.z, 0.0F, 0.0F, 0.0F, 1.0F};
    const HaylenBytes bytes = {places, sizeof places};
    const HaylenResult written = views->write(state->dataViews.self, state->places, 0, bytes, error);
    return written == HAYLEN_RESULT_OK ? worlds->writeTransforms(state->worlds.self, state->instances, 2, state->places, error) : written;
}

static HaylenResult sceneSetLit(void* self, bool lit, HaylenError* error) {
    SceneState* state = (SceneState*)self;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    return lit ? sceneAddLight(state, error) : worlds->removeLight(state->worlds.self, state->light, error);
}

static HaylenResult sceneRender(void* self, HaylenError* error) {
    const SceneState* state = (const SceneState*)self;
    const HaylenGraphics3DViews3DTable* views = (const HaylenGraphics3DViews3DTable*)state->views.table;
    HaylenGraphics3DViews3DOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_VIEWS3D_OPTIONS_TYPE;
    options.target = state->target;
    return views->render(state->views.self, state->world, state->camera, &options, error);
}

// Keeps the pixels of a read, which live only during the call.
static HaylenResult sceneReceive(void* user, const HaylenStruct* arguments, HaylenError* error) {
    SceneState* state = (SceneState*)user;
    const HaylenGraphicsReadbacksPixels* read = (const HaylenGraphicsReadbacksPixels*)arguments;
    if (read->outcome != HAYLEN_GRAPHICS_READBACKS_OUTCOME_COMPLETED || read->pixels.size != sizeof state->pixels) {
        error->write(error->user, sceneText("The scene did not read back whole."), sceneText(""));
        return HAYLEN_RESULT_FAILED;
    }

    memcpy(state->pixels, read->pixels.data, sizeof state->pixels);
    ++state->reads;
    return HAYLEN_RESULT_OK;
}

static HaylenResult sceneRead(void* self, HaylenError* error) {
    SceneState* state = (SceneState*)self;
    const HaylenGraphicsReadbacksTable* readbacks = (const HaylenGraphicsReadbacksTable*)state->readbacks.table;
    const HaylenCallback receive = {sceneReceive, state, NULL};
    return readbacks->readTarget(state->readbacks.self, state->target, HAYLEN_GRAPHICS_READBACKS_VALUES_BYTES, state->owner, receive, error);
}

static uint32_t sceneGetReads(void* self) {
    const SceneState* state = (const SceneState*)self;
    return state->reads;
}

static uint32_t sceneGetPixel(void* self, uint32_t x, uint32_t y) {
    const SceneState* state = (const SceneState*)self;
    return state->pixels[y * TEST_SCENE_SIDE + x];
}

static uint32_t sceneGetReleases(void* self) {
    const SceneState* state = (const SceneState*)self;
    return state->releases;
}

static void sceneRetire(void* self) {
    SceneState* state = (SceneState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static HaylenResult wallListDependencies(void* self, HaylenSink dependencies, HaylenError* error) {
    (void)self;
    (void)dependencies;
    (void)error;
    return HAYLEN_RESULT_OK;
}

// Each square stands under the one before it, one meter to its right.
static HaylenResult wallFinalize(void* self, HaylenError* error) {
    SceneAsset* asset = (SceneAsset*)self;
    SceneState* state = asset->state;
    const HaylenGraphics3DModels3DTable* models = (const HaylenGraphics3DModels3DTable*)state->models.table;
    HaylenGraphics3DModels3DNode nodes[SCENE_SQUARES];
    HaylenGraphics3DModels3DOptions options;
    memset(nodes, 0, sizeof nodes);
    for (uint32_t index = 0; index < asset->squares; ++index) {
        nodes[index].header.type = HAYLEN_GRAPHICS3D_MODELS3D_NODE_TYPE;
        nodes[index].setsParent = index > 0;
        nodes[index].parent = index > 0 ? index - 1 : 0;
        nodes[index].position.x = index > 0 ? 1.0F : 0.0F;
        nodes[index].mesh = state->mesh;
        nodes[index].materials = &state->material;
        nodes[index].materialsCount = 1;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MODELS3D_OPTIONS_TYPE;
    options.nodes = nodes;
    options.nodesCount = asset->squares;
    return models->create(state->models.self, state->owner, &options, &asset->model, error);
}

// The engine reloads the assets of a type that hands out one of its objects.
static HaylenResult wallReload(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    (void)self;
    (void)request;
    reader->release(file.self);
    error->write(error->user, sceneText("The walls reload through the engine."), sceneText(""));
    return HAYLEN_RESULT_UNSUPPORTED;
}

static HaylenInstance wallGetValue(void* self) {
    const SceneAsset* asset = (const SceneAsset*)self;
    const HaylenGraphics3DModels3DTable* models = (const HaylenGraphics3DModels3DTable*)asset->state->models.table;
    HaylenInstance value = {0, NULL};
    if (models->getInstance(asset->state->models.self, asset->model, &value, NULL) != HAYLEN_RESULT_OK) {
        value.pointer = NULL;
    }

    return value;
}

static void wallRelease(void* self) {
    SceneAsset* asset = (SceneAsset*)self;
    const HaylenGraphics3DModels3DTable* models = (const HaylenGraphics3DModels3DTable*)asset->state->models.table;
    if (asset->model != 0 && models->release(asset->state->models.self, asset->model, NULL) == HAYLEN_RESULT_OK) {
        ++asset->state->releases;
    }

    free(asset);
}

static void wallsDescribe(void* self, HaylenAssetsTypeDescription* result) {
    (void)self;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = sceneText("c-scene.wall");
    result->value = sceneText("Model3D");
}

static void wallsListExtensions(void* self, HaylenSink extensions) {
    HaylenAssetsTypeExtension extension;
    (void)self;
    memset(&extension, 0, sizeof extension);
    extension.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
    extension.text = sceneText(".wall");
    extensions.write(extensions.user, &extension);
}

static void wallsListOptions(void* self, HaylenSink options) {
    (void)self;
    (void)options;
}

// Reads the digit of a wall through a data view and releases the file.
static HaylenResult wallsRead(const SceneState* state, HaylenObject file, uint32_t* squares, HaylenError* error) {
    const HaylenIoPackageReaderTable* reader = (const HaylenIoPackageReaderTable*)file.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    varn_dataview* range = NULL;
    HaylenBytes bytes = {0};
    uint64_t read = 0;
    HaylenResult result = views->allocate(state->dataViews.self, 1, &range, error);
    if (result == HAYLEN_RESULT_OK) {
        result = reader->read(file.self, 0, range, &read, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, range, &bytes, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        const char digit = read == 1 ? *(const char*)bytes.data : '0';
        *squares = digit >= '1' && digit <= '9' ? (uint32_t)(digit - '0') : 0;
    }

    if (range != NULL) {
        views->release(state->dataViews.self, range, NULL);
    }

    reader->release(file.self);
    return result;
}

static HaylenResult wallsDecode(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error) {
    static const HaylenAssetsAssetTable wallTable = {wallListDependencies, wallFinalize, wallReload, wallGetValue, wallRelease};
    SceneState* state = (SceneState*)self;
    SceneAsset* asset = NULL;
    uint32_t squares = 0;
    const HaylenResult read = wallsRead(state, file, &squares, error);
    (void)request;
    if (read != HAYLEN_RESULT_OK) {
        return read;
    }

    if (squares == 0) {
        error->write(error->user, sceneText("The file holds no number of squares."), sceneText(""));
        return HAYLEN_RESULT_FAILED;
    }

    asset = (SceneAsset*)calloc(1, sizeof *asset);
    if (asset == NULL) {
        error->write(error->user, sceneText("The wall has no memory to load into."), sceneText(""));
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    asset->state = state;
    asset->squares = squares;
    result->table = &wallTable;
    result->self = asset;
    return HAYLEN_RESULT_OK;
}

static HaylenResult sceneAddType(SceneState* state, HaylenError* error) {
    static const HaylenAssetsTypeTable typeTable = {wallsDescribe, wallsListExtensions, wallsListOptions, wallsDecode};
    const HaylenAssetsTypesTable* assetTypes = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenObject type = {&typeTable, state};
    HaylenHandle added = 0;
    return assetTypes->add(state->assetTypes.self, type, state->owner, &added, error);
}

static HaylenResult sceneStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    typedef HaylenResult (*Step)(SceneState*, HaylenError*);
    static const Step steps[] = {sceneMakeMesh, sceneMakeMaterial, sceneMakeWorld, sceneMakeView, sceneAddType};
    SceneState* state = (SceneState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    for (size_t step = 0; step < sizeof steps / sizeof steps[0] && result == HAYLEN_RESULT_OK; ++step) {
        result = steps[step](state, error);
    }

    return result;
}

static void sceneStop(void* self) {
    SceneState* state = (SceneState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    sceneRetire(state);
    if (state->places != NULL) {
        views->release(state->dataViews.self, state->places, NULL);
        state->places = NULL;
    }
}

// Lets go of what a failed start left, and frees the state.
static void sceneRelease(void* self) {
    sceneStop(self);
    free(self);
}

static void sceneRequire(SceneState* state, size_t index, const char* service, HaylenObject* resolved) {
    state->requirements[index].service = sceneText(service);
    state->requirements[index].resolved = resolved;
}

// The state of each definition holds everything that the definition points to, which `sceneRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_scene(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestSceneTable table = {sceneDecodeModel, sceneHasModel, sceneMove, sceneSetLit, sceneRender, sceneRead, sceneGetReads, sceneGetPixel, sceneGetReleases, sceneRetire};
    SceneState* state = (SceneState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = sceneText(TEST_SCENE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    sceneRequire(state, 0, HAYLEN_CORE_LIFETIMES_SERVICE, &state->lifetimes);
    sceneRequire(state, 1, HAYLEN_ASSETS_TYPES_SERVICE, &state->assetTypes);
    sceneRequire(state, 2, HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, &state->dataViews);
    sceneRequire(state, 3, HAYLEN_GRAPHICS_TEXTURES_SERVICE, &state->textures);
    sceneRequire(state, 4, HAYLEN_GRAPHICS_RENDER_TARGETS_SERVICE, &state->targets);
    sceneRequire(state, 5, HAYLEN_GRAPHICS_READBACKS_SERVICE, &state->readbacks);
    sceneRequire(state, 6, HAYLEN_GRAPHICS3D_MESHES3D_SERVICE, &state->meshes);
    sceneRequire(state, 7, HAYLEN_GRAPHICS3D_MATERIALS3D_SERVICE, &state->materials);
    sceneRequire(state, 8, HAYLEN_GRAPHICS3D_MODELS3D_SERVICE, &state->models);
    sceneRequire(state, 9, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SERVICE, &state->worlds);
    sceneRequire(state, 10, HAYLEN_GRAPHICS3D_CAMERAS3D_SERVICE, &state->cameras);
    sceneRequire(state, 11, HAYLEN_GRAPHICS3D_VIEWS3D_SERVICE, &state->views);

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = sceneText("c-scene");
    definition->name = sceneText("Scene of C");
    definition->version = sceneText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = SCENE_REQUIREMENTS;
    definition->self = state;
    definition->start = sceneStart;
    definition->stop = sceneStop;
    definition->release = sceneRelease;
    return HAYLEN_RESULT_OK;
}
