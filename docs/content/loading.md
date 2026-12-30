# 📥 Loading and delivering content

This guide explains, from the side of an app, how its Lua code and its assets reach the device and then memory. It covers what happens to `source/` and `content/` in development and in a release, when autoloads run, how assets load at once, in the background and in preload groups, and how scenes load them. It also covers when the bytes of an asset are on the device, which caches hold what, how each platform and store ships the same content, and how to publish updates and keep your keys. The [content guide](content.md) describes the formats, the cryptography, the tools and the local store in depth.

## Your first loading screen

This app shows a growing bar while it loads a level and then fades to its picture, the `logo.png` that every new app has in its `content/` folder. Make an app with `haylen app new my-game`, put this in its `source/main.lua` in the place of what is there and start it with `haylen app run my-game`:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

-- The files that the level needs, which load together under one name.
assets.defineGroup('level', {'logo.png'})

local Level = {}

function Level:load(context)
    context:preloadAsync({'level'}):await()
    -- One picture loads in an instant, so these steps stand for the many files of a real level.
    for step = 1, 10 do
        context:progress(step / 10)
        timer.waitAsync(0.1):await()
    end
    self.picture = graphics2d.newSprite(assets.load('logo.png'))
    self.picture.x, self.picture.y = 960, 540
end

function Level:ui()
    graphics2d.beginScreen()
    self.picture:draw()
end

function Level:unload()
    assets.unloadGroup('level')
end

-- The view that shows while the level loads: a bar that grows to the right.
local Loading = {}

function Loading:ui(progress)
    graphics2d.beginScreen()
    graphics2d.drawText(nil, 'Loading', 960, 480, {size = 48, anchor = {0.5, 0.5}})
    graphics2d.drawShape({660, 530, 600, 20}, {radius = 10, color = '#FF2A313A'})
    graphics2d.drawShape({660, 530, 600 * progress.value, 20}, {radius = 10, color = '#FFF2B23A'})
end

scene.push(Level, {duration = 0.5, loading = Loading})
```

The hook `load` runs before the level enters, and each `:await()` in it waits without stopping the app, so the bar keeps moving. The hook `unload` runs when the level leaves the stack and lets go of its files. A real level lists its maps, images and sounds in the group and drops the loop.

These words come back on this page:

- An **asset** is a file of the `content/` folder that the app uses, such as an image, a sound or a map.
- To **decode** a file is to turn it into the form that the device draws or plays, such as a PNG file into pixels. A decoded image takes much more memory than its file.
- The **package** is `haylen.json` with the folders `source/` and `content/`, which is what the engine runs.
- A **release** is the package as it ships: compressed, encrypted and signed. Its data lives in large files, the **shards**, and a signed list, the **manifest**, says what they hold.
- The **store** of the app on the device, or local store, is the folder that keeps what the app downloaded.

For a first game, read [loading an asset](#loading-an-asset), [preload groups](#preload-groups) and [scenes](#scenes). Come back for [delivery](#delivery) when the app grows too large to ship at once, for [platforms and stores](#platforms-and-stores) and [keys](#keys) before the first release, and for [updates](#updates) after it.

## Development and release

An app runs in development whenever it plays its package as it is. That happens in the desktop player of `haylen app run <app>`, and in the Debug configuration of `haylen app run`, `haylen app build` and `haylen app prepare` on every target. It runs as a release in the Release configuration, which ships the package only as its protected release, as the [distribution guide](../tools/distribution.md) describes.

| Folder | Development | Release |
| --- | --- | --- |
| `source/` | The Lua files ship as text. The engine compiles a module the first time `require` asks for it. With `--dev` or the development server, a saved module reloads in place, as [hot reload](../core/lua.md#hot-reload) describes. | The content tool compiles every module into Lua bytecode when the release builds. The bytecode goes with `haylen.json` and the manifest and Lua modules of every plugin into the app domain, `app.hmanifest` and its shards, encrypted and signed. No Lua text ships. Calls such as `require('scenes.menu')`, the autoloads and `source/main.lua` resolve the same names as in development. The app domain always ships with the build of the app and never downloads, as [Lua bytecode](content.md#lua-bytecode) describes. |
| `content/` | The files ship as they are, in a folder, a zip archive or the bundle, and `assets` reads them directly. The delivery rules of `haylen.json` still apply, as [development](#development) describes. A saved file reloads its assets in place. | Every file is split into chunks, which are compressed, encrypted and authenticated one by one and stored in the shards of the content domain, `content.hmanifest`. A file keeps its bytes, so it decodes exactly as in development. The shards ship with the app, with two exceptions that [delivery](#delivery) describes: the shards that only later deliveries use stay on the server when the app names one, and the shards of packs go to the store that delivers them. |

The only file of the package that a release shows outside its shards is the splash logo, which the system draws before the engine starts. Nothing in app code changes between the two. The same `assets.load`, `assets.loadAsync`, preload groups and scene hooks work on a folder, a zip archive and a protected release.

## A small game needs no configuration

An app without a `content` section in `haylen.json` has every asset `required`. Everything ships with the app, and nothing downloads. In the Release configuration the engine chunks, compresses, encrypts, signs and lays out the release on its own. The folder of the app is the ordinary package.

```text
my-game/
  haylen.json
  source/
    main.lua
    scenes/
  content/
    images/
    audio/
    maps/
    preload.json
```

```json
{
    "name": "My Game",
    "identifier": "com.example.mygame",
    "version": "1.0.0",
    "category": "game",
    "design": {"width": 1920, "height": 1080, "scaling": "expand"}
}
```

These commands build what each store receives. The first release build of an app creates its keys and asks you to back them up, as [keys](#keys) describes.

```sh
# Apple: builds and verifies the release app with the release and the bootstrap in the generated Xcode project.
haylen app build ~/apps/my-game --target ios --config Release
# Apple: builds, verifies and runs the release on a device or a simulator.
haylen app run ~/apps/my-game --target ios-simulator --config Release

# Android: creates the upload key once, then builds, verifies and installs the release APK.
haylen app sign ~/apps/my-game --target android
haylen app run ~/apps/my-game --target android --config Release
# Android: builds the App Bundle for Google Play with its asset packs into dist/.
haylen app package ~/apps/my-game --target android --format bundle

# Steam: builds the release on a machine of the platform and lays out its depots for SteamPipe.
haylen app package ~/apps/my-game --target windows --format steam --option appId=1000 --option depots=windows=1001

# Web: makes the site in build/apps/my-game-<hash>/web-release/products/, or serves it on this machine with byte ranges.
haylen app build ~/apps/my-game --target web --config Release
haylen app run ~/apps/my-game --target web --config Release
```

For each of them the engine does the same steps:

1. It compiles the shaders whose sources changed and compiles the Lua modules into bytecode.
2. It builds the two domains of the release with the profile of the target, `apple`, `android`, `windows`, `linux` or `web`, reusing the shards of the previous release and the build cache of the app.
3. It writes the bootstrap that seals the keys of the app into its binary.
4. It places the release where the runtime of the platform reads it.

The verification of every release build, which `app build`, `app run` and `app package` run, also inspects the built app for anything that a release never holds. [Platforms and stores](#platforms-and-stores) shows what each of them contains.

## Autoload, preload, delivery and cache

Four mechanisms decide when code and assets are ready. Each solves a different problem.

| Concept | What it decides | Lifetime | Downloads |
| --- | --- | --- | --- |
| [Autoload](#autoloads) | Lua modules of the app that load before `source/main.lua` and serve every scene. | The whole run of the app. | Never, since the code of an app ships with its build. |
| [Preload group](#preload-groups) | Assets that load and decode into memory together and stay there. | Until `assets.unloadGroup`. | It downloads its assets that are not on the device before it loads them. |
| [Delivery](#delivery) | When the encrypted bytes of an asset are on the device: before the start, in the background or on request. | On the disk, in the app or in the local store. | Assets with `prefetch` and `onDemand` download, and required assets only when the device lacks them, as on the web. |
| [Asset cache](#caches-and-memory) | The reuse of an asset that is already decoded in memory. | While anything holds the asset. | Never by itself. |

A delivery never decodes an asset into memory, and a preload group never decides where bytes are stored. So a game of several gigabytes with every asset required starts with only the assets that its first scenes load in memory.

## Startup

The engine starts an app in a fixed order.

1. The runtime opens the package. A release verifies the signatures of both manifests, checks them against the build of the app and decrypts their catalogs, which name the files. On the web, the page downloads the two manifests and the shards of the app domain before this step.
2. The runtime reads `haylen.json` and creates the window and the engine, and the built-in plugins start.
3. In a release, the content manager looks on a worker thread for required content that the device lacks. It holds the start of the app while that content downloads, behind the [update screen](content.md#the-update-screen). Then it brings the content that the engine reads before any Lua runs, the group manifest of `content.groups` and the languages of the `localization` section, when a rule delivers them later. Content that ships with the app is there, so the app goes on in the next frames.
4. The autoloads of `haylen.json` load in order, and each one gets `start`.
5. The file `source/main.lua` runs, and the engine publishes `appStarted`.
6. Once the app runs, the content manager removes from its store what no retained content uses and downloads the `prefetch` content. With updates on, it checks the channel of the app in the background.

The engine decodes no asset of `content/` on its own, except the few files that `haylen.json` names for the start: the group manifest of the delivery rules and the language files of the `localization` section, which it reads once they are on the device. Every other asset enters memory only when the app asks for it: through `assets.load`, `assets.loadAsync`, a preload group, the `load` hook of a scene that preloads, or another asset that depends on it, such as the images of a map or an atlas. Required assets, prefetched assets once they arrived and the assets of an installed pack are on the device, and they stay out of memory until then. Being on the disk never means being in memory.

## Autoloads

An autoload is a Lua module of the app that loads before the first scene and lives for the whole app. It receives the callbacks of the [lifecycle](../core/lifecycle.md#autoloads): `start`, `fixedUpdate`, `update`, `lateUpdate`, `render`, `ui` and `stop`. It holds what every scene shares, such as the profile of the player, the music or a connection.

```json
{
    "name": "My Game",
    "identifier": "com.example.mygame",
    "lua": {"autoloads": ["state.player-data"]}
}
```

```lua
-- The file `source/state/player-data.lua`.
local storage = require('haylen.storage')

local playerData = {coins = 0}

function playerData:start()
    if storage.exists('profile.json') then
        self.coins = storage.readJson('profile.json').coins
    end
end

function playerData:stop()
    storage.writeJson('profile.json', {coins = self.coins})
end

return playerData
```

```lua
-- Any module reaches the autoload by its name or by requiring its module.
local haylen = require('haylen')

local playerData = haylen.autoloads.playerData
playerData.coins = playerData.coins + 10
print(require('state.player-data') == playerData)
```

The autoloads of `haylen.json` load in their order before `source/main.lua`, after the plugins started and after the required content is on the device. The function `haylen.autoload(module)` adds one while the app runs. A restart, such as `content.apply()` or a changed `haylen.json` in development, stops them from the last to the first and loads them again in a fresh Lua state.

In a release an autoload is Lua bytecode in the encrypted app domain, like every other module. So it belongs to the build of the app: it ships with it, never downloads, and a content update never changes it. Its `start` may load required assets with `assets.load`. An asset that downloads later loads with `assets.loadAsync`, since a synchronous load never waits for the network.

## Loading an asset

The function [`assets.load(path)`](../lua-api/assets.md#assetsloadpath-type-options) loads an asset at once on the frame thread and returns it. It reads the file, which in a release authenticates, decrypts and decompresses the chunks of that file alone. Then it decodes the file and creates its GPU resources. A synchronous load never waits for the network. So an asset that is not on the device yet, such as an `onDemand` asset that nothing brought, raises an error that tells you to use `loadAsync` or a preload group, and so do `assets.json`, `assets.text` and `assets.bytes`. In development the same assets raise the same error, so the mistake shows long before a release.

The function [`assets.loadAsync(path)`](../lua-api/assets.md#assetsloadasyncpath-type-options) returns a promise and does the work away from the frame thread.

1. An asset that is not on the device downloads first. The content manager fetches the encrypted records of its chunks, verifies each one and keeps it in the local store, as [downloads](content.md#downloads) describes. The files that the asset names come down the same way once it decoded, and it then decodes again with them.
2. The I/O pool reads the file, which in a release reads, authenticates, decrypts and decompresses its chunks.
3. The task pool decodes it, such as an image into pixels or a map into its data.
4. The frame thread creates its GPU resources within the upload budget of the frame, and the promise resolves.

A failed download rejects the promise with its message, and `:await()` returns `nil` and the message. The upload budget is the time of each frame spent creating GPU resources, which [`assets.setUploadBudget`](../lua-api/assets.md#assetssetuploadbudgetseconds) changes. A larger budget shortens a loading screen, since more assets finish per frame, and it makes those frames longer, so it suits a screen that a transition covers. On the web, which runs on one thread, the jobs of the pools run inside the frame between the other work.

```lua
local async = require('async')
local assets = require('haylen.assets')

async.spawn(function()
    local map, err = assets.loadAsync('world/asia/maps/tokyo.tmj'):await()
    if not map then
        print('Tokyo did not load: ' .. err)
        return
    end
    print('Tokyo is ready.')
end)
```

### Assets from bytes

An app also makes assets from bytes that never were files of its package, such as a picture or a level that it downloaded, a model that the person picked or a recording of the [storage](../lua-api/storage.md). The function [`assets.decode(name, bytes)`](../lua-api/assets.md#assetsdecodename-bytes-type-options) runs the decoder and the finalizer of the type of the name on them, at once, and `assets.decodeAsync` decodes on the task pool. Every asset type takes bytes this way, the types of plugins and scripts too, so nothing about a type changes for bytes. The name stands for the path: its extension picks the type, messages name it, and the files that the asset names, such as the tilesets of a map, load from the package as a load of a file loads them. An asset from bytes stays out of the asset cache and its events, since no path of the package names it. A plugin makes assets from bytes the same way with `decode` of the service `haylen.assets.Assets`.

```lua
local async = require('async')
local assets = require('haylen.assets')
local storage = require('haylen.storage')
local tiled = require('haylen.tiled')

async.spawn(function()
    local bytes, problem = storage.readTextAsync('levels/shared.tmj'):await()
    if not bytes then
        print(problem)
        return
    end

    local level, message = assets.decodeAsync('levels/shared.tmj', bytes):await()
    print(level and tiled.newMap(level).width or message)
end)
```

### Asset types of plugins

A plugin of any language adds an asset type through the registry `haylen.assets.Types` of the [plugin contract](../tools/contract.md), such as the engine part of a plugin that reads a format of its own. Its type implements the interface `haylen.assets.Type`. The function `describe` gives its name, which is the id of the plugin, a dot and a `camelCase` word, such as `maps.heightMap`, and whether its assets reload in place. The functions `listExtensions` and `listOptions` give the extensions whose files load as the type and the options that its loads take. The asset manager reads the file on the I/O pool and calls `decode` on the task pool with a reader of its bytes, which reads them in ranges, and the path and options of the load. The asset that `decode` returns implements `haylen.assets.Asset`: `listDependencies` names the assets it needs, which load through the cache first, `finalize` finishes it on the frame thread, `reload` reads a changed file into it in place, `getValue` hands out its value as an object of a type that the plugin registered in the [type registry](../core/types.md#types-of-plugins), and `release` frees it once the cache lets it go. The type ends with the owner that `add` takes, and an asset of the type then leaves the cache like any asset of a removed type.

The function `replace` of the registry puts a type of the plugin in the place of a type of another plugin with the same name, such as a faster reader of `maps.heightMap`, and the type that it replaced answers again once the owner of the replacement ends. A replacement without extensions keeps the ones of the type that it replaces. A type of the engine, such as `texture`, takes a replacement whose loads hand out the same kind of object, as [objects of the engine](#objects-of-the-engine-from-a-plugin) describes, and a C++ plugin also replaces it with `assets::Manager::replaceType`. The function `addExtensions` makes the files of more extensions load as a type that exists, such as `.hmap` files as `maps.heightMap`, until its owner ends or `remove` takes its handle.

Such a type joins the delivery, the cache, the preload groups and the hot reload of every other asset type. Scripts load its files with `assets.load` and read its value through the property `value` of the [`Asset`](../lua-api/assets.md#asset) that the load hands out, with the properties that the plugin registered. A plugin loads the assets of any type, its own and those of the engine, through the service `haylen.assets.Assets`, which holds each asset under an owner until `release` or the end of the owner, and reads the value of an asset with `getValue`: the object of a type of a plugin, or the object of a type of the engine that shares its value, such as the texture of an asset of `texture`, which `Textures.fromInstance` turns into a handle, or the skeleton of one of `skeleton2d`, which `Skeletons2D.fromInstance` does. The object lives as long as the handle of the asset or a handle of its own. A name without the id of its plugin, a name that another type has and an extension without its dot fail `add` with `invalid` and a sentence that names the type.

```c
static void typeDescribe(void* self, HaylenAssetsTypeDescription* result) {
    (void)self;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = mapsText("maps.heightMap");
    result->reloads = true;
}

static void typeListExtensions(void* self, HaylenSink extensions) {
    HaylenAssetsTypeExtension extension;
    (void)self;
    memset(&extension, 0, sizeof extension);
    extension.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
    extension.text = mapsText(".heights");
    extensions.write(extensions.user, &extension);
}

// The plugin adds its type in its start, under an owner that ends when it stops.
static const HaylenAssetsTypeTable typeTable = {.describe = typeDescribe, .listExtensions = typeListExtensions, .decode = typeDecode};
const HaylenObject type = {&typeTable, state};
return assetTypes->add(state->assetTypes.self, type, state->owner, &state->heightMaps, error);
```

```lua
local assets = require('haylen.assets')

local island = assets.load('maps/island.heights')
print(island.type, island.value.width)
```

### Groups from a plugin

A plugin loads many assets together through the same service, in the preload groups that scripts use, by the same names. The function `defineGroup` names files and folders, `preloadGroup` loads them behind a loading screen, and `unloadGroup` lets them go. The callback of a preload hears `progress` with the share that finished and at last `loaded`, with a sentence for each asset that failed. The end of its owner drops the callback, while the group loads on. The function `getGroup` tells how far a group is, `listGroups` writes every group, and `listGroupPaths` writes the files of one. Whether a group is on the device already tells `isGroupLocal` of [`haylen.content.Downloads`](content.md#the-downloads-from-a-plugin).

<!-- example
struct Castle {
    void example(haylen::core::Engine& engine, HaylenOwner owner);
    void showProgress(double progress);
    void openCastle(bool complete);
};
void Castle::example(haylen::core::Engine& engine, HaylenOwner owner)
-->
```cpp
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/core/ContractCallback.hpp"

using haylen::assets::AssetsClient;

const auto assets = engine.getClient<AssetsClient>();
const std::array entries{AssetsClient::GroupEntry::toC({.path = "levels/castle/"}), AssetsClient::GroupEntry::toC({.path = "music/castle.ogg"})};
assets.defineGroup("castle", entries);
// clang-format off
assets.preloadGroup("castle", owner, haylen::core::ContractCallback::make<AssetsClient::GroupEvent>([this](const AssetsClient::GroupEvent& event) {
    showProgress(event.progress);
    if (event.kind == AssetsClient::GroupEventKind::Loaded) {
        openCastle(event.failures.empty());
    }
}));
// clang-format on
```

### Objects of the engine from a plugin

The assets of a plugin can be objects of the engine, such as a texture that the plugin fills from a file of its own or a model that it makes of its meshes and materials. The type names the registered type of the object as the `value` of its description, such as `Texture`, and `getValue` of its asset returns the object, such as the instance that `Textures.getInstance` gives for the handle of a texture, `Sounds.getInstance` for a sound or `Models3D.getInstance` for a model. Every load then hands out an object like any other, to scripts, the UI, the mixer and every renderer.

The types `texture`, `sound`, `spriteAtlas2d`, `skeleton2d`, `model3d`, `terrain3d`, `tileset3d`, `tileMap3d`, `navMesh2d`, `navMesh3d`, `particles2d`, `particles3d`, `stateGraph` and `timeline3d` of the engine share their values this way, as `Texture`, `Sound`, `SpriteAtlas2D`, `Skeleton2D`, `Model3D`, `Terrain3D`, `Tileset3D`, `TileMap3D`, `NavMesh2D`, `NavMesh3D`, `ParticleEffect2D`, `ParticleEffect3D`, `StateGraph` and `Timeline3D`. These rules hold for such a type:

- A load that names the type of the engine finds the type of the plugin by the extension. So `ui.image('art/floor.tile')` and a material that names `art/floor.tile` work. When two types claim one extension, the one added last answers.
- The loads take the options of the type of the engine, such as `filter`, besides the options of the plugin. The engine checks them, and the plugin reads them from the request and makes its object with them.
- The engine reloads the asset. A changed file decodes again, and the new object gives the live one its contents, so the type leaves `reloads` false. A lost GPU device brings the object back the same way. An object whose type left before that stays empty, and the log names it. A skeleton or an atlas stays as it was made instead, as those of the engine do, and the next load makes another from the changed file. A state graph and a timeline of a plugin do the same. The copies of a model in the trees of the app follow the changed file, even one with other nodes.
- The object keeps the asset of the plugin until nothing holds it. The engine then calls `release` on the frame thread, where the plugin releases its handle.
- A type with the name of the type of the engine takes its place through `replace`, until the owner ends. It loads every file of that type, so a replacement of `texture` also decodes the PNG images of the app.

```c
static void typeDescribe(void* self, HaylenAssetsTypeDescription* result) {
    (void)self;
    memset(result, 0, sizeof *result);
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = tilesText("tiles.tile");
    result->value = tilesText("Texture");
}

// The function "tileFinalize" made the texture with "Textures.create" on the frame thread.
static HaylenInstance tileGetValue(void* self) {
    const TilesAsset* asset = (const TilesAsset*)self;
    const HaylenGraphicsTexturesTable* textures = (const HaylenGraphicsTexturesTable*)asset->state->textures.table;
    HaylenInstance value = {0, NULL};
    (void)textures->getInstance(asset->state->textures.self, asset->texture, &value, NULL);
    return value;
}
```

A type whose files hold models makes its asset with `haylen.graphics3d.Models3D.create` in `finalize`, from a list of nodes with their places, meshes and materials, each after its parent. Every load of `model3d` then finds its files, so `assets.load('models/garden.wall')` returns a [`Model3D`](../lua-api/graphics3d.md#model3d):

```c
static HaylenResult wallFinalize(void* self, HaylenError* error) {
    WallAsset* asset = (WallAsset*)self;
    const HaylenGraphics3DModels3DTable* models = (const HaylenGraphics3DModels3DTable*)asset->state->models.table;
    HaylenGraphics3DModels3DNode nodes[2];
    HaylenGraphics3DModels3DOptions options;
    memset(nodes, 0, sizeof nodes);
    nodes[0].header.type = HAYLEN_GRAPHICS3D_MODELS3D_NODE_TYPE;
    nodes[0].name = wallText("post");
    nodes[0].mesh = asset->post;
    nodes[0].materials = &asset->wood;
    nodes[0].materialsCount = 1;

    // The gate hangs on the post, one meter to its right.
    nodes[1].header.type = HAYLEN_GRAPHICS3D_MODELS3D_NODE_TYPE;
    nodes[1].name = wallText("gate");
    nodes[1].setsParent = true;
    nodes[1].parent = 0;
    nodes[1].position.x = 1.0F;
    nodes[1].mesh = asset->gate;
    nodes[1].materials = &asset->wood;
    nodes[1].materialsCount = 1;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS3D_MODELS3D_OPTIONS_TYPE;
    options.nodes = nodes;
    options.nodesCount = 2;
    return models->create(asset->state->models.self, asset->state->owner, &options, &asset->model, error);
}
```

A plugin of C++ adds a type whose loads hand out a `graphics::Texture` or a `graphics3d::Model3D` with `addType`. The plugin that owns a kind of object shares it with the types of plugins through `assets::Manager::addKind`, whose first function takes the object that a plugin made. A type whose loads hand out a `std::shared_ptr` registers the object behind the pointer. The class of that object derives `assets::SharedAsset` (`haylen/assets/SharedAsset.hpp`), whose `shared_from_this` holds the asset as a load does, so an object that a plugin takes by its address stays loaded, reloads and answers the next load. A last function gives the live object the contents of the one that a changed file made:

```cpp
// The type "score" of the engine hands out a "std::shared_ptr<Score>", and the class "Score" derives "haylen::assets::SharedAsset<Score>".
engine.getTypes().add<Score>();
// clang-format off
engine.getAssets().addKind<std::shared_ptr<Score>, Score>("score", engine.getTypes(), [](Score& score, const haylen::assets::Manager::Request&) {
    return score.shared_from_this();
}, [](const std::shared_ptr<Score>& live, const std::shared_ptr<Score>& made, const haylen::assets::Manager::Request&) {
    live->assign(*made);
});
// clang-format on
```

### Files of other formats

A plugin brings files of a format that the engine does not read in one of four ways. Pick the first one that fits.

| What the plugin has | What it adds | What a load hands out |
| --- | --- | --- |
| A decoder of an image, a sound, a font, a video or a vector image | The decoder, in the registry of its kind, such as `haylen.audio.Decoders`, and the extension with `addExtensions` | The value of the type of the engine, such as a Sound |
| A way to turn its files into files that an asset type reads, such as a scene of an editor into a GLB model | A converter, with `addConverter` | The value of that type, such as a Model3D |
| An object of the engine that it makes itself, such as a texture that it paints or a model that it builds from its file | An asset type with a [`value`](#objects-of-the-engine-from-a-plugin), with `add` | The object of the engine, a Texture, a Model3D or a Terrain3D |
| Data that no type of the engine holds | An asset type of its own, with `add` | An [`Asset`](../lua-api/assets.md#asset) with the value of the plugin |

A converter runs before the reader of an existing asset type. It receives the bytes of the source file and writes the bytes of the converted file, and the load goes on as if the package held that file. So the options, the cache, the preload groups, the hot reload and the value are those of the type, and `assets.load('props/lamp.scene')` returns a model that every function of 3D takes. The converter runs on the task pool, or on the frame thread for a load that answers at once, so it keeps no state of a file.

These rules hold for every converter:

- The converted file is input like any other. It holds at most 1 GiB, the largest whole read of a package, and the reader of the type checks its bytes. A failure names the source file and the extension of the converter.
- The reader finds the format by the bytes, never by the extension, so a converter of textures writes a PNG image or a KTX2 texture as it likes.
- A converter reads one file. The files that the converted file names, such as the images of a model, resolve from the folder of the source file, and a change of one of them reloads the asset.
- Of two converters of one extension, the one added last answers. The one before it answers again once the other leaves.
- Once a converter left, the assets that it made stay with whoever holds them. A new load of its files fails with a sentence that names the extension that lost its converter.

A plugin of any language implements the interface `haylen.assets.Converter` and adds it to `haylen.assets.Types`.

```c
static HaylenResult lampConvert(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenSink chunks, HaylenError* error) {
    HaylenAssetsConverterChunk chunk;
    memset(&chunk, 0, sizeof chunk);
    chunk.header.type = HAYLEN_ASSETS_CONVERTER_CHUNK_TYPE;

    // The function "lampWriteGlb" reads the file, releases it and makes the GLB file in the memory of the plugin.
    const HaylenResult result = lampWriteGlb(self, file, request->path, &chunk.data, error);
    if (result == HAYLEN_RESULT_OK) {
        chunks.write(chunks.user, &chunk);
    }

    return result;
}

static const HaylenAssetsConverterTable converterTable = {lampConvert};
const HaylenObject converter = {&converterTable, state};
const HaylenString extension = lampText(".scene");
return assetTypes->addConverter(state->assetTypes.self, lampText("model3d"), &extension, 1, converter, state->owner, &state->scenes, error);
```

A plugin of C++ hands `assets::Manager::addConverter` a function that takes the request and returns the bytes.

```cpp
engine.getAssets().addConverter("texture", {".layers"}, [](assets::Manager::Request& request) { return Layers::toPng(request.bytes); }, getLifetime());
```

A build converts the models of the formats that Blender reads into GLB files. A plugin that converts or loads such a format while the app runs, such as `.fbx`, also names it in an [`assetFormat`](../reference/plugin-json.md#types-of-the-core) contribution of its `plugin.json`, so the package carries the files as they are. Files that change only when the developer saves them convert best before the app ships, with a [tool extension](../tools/extensions.md), so the app carries no converter.

### Asset ids

An asset can take an id that stays the same when the asset moves or takes another name, so the scenes, prefabs and other files that name it keep finding it. A file beside the asset with the name of the asset and the extension `.id`, such as `content/images/hero.png.id` for `content/images/hero.png`, holds its id, such as `hero`. An id is 1 to 128 letters, digits, dots, dashes and underscores, starting with a letter or a digit, and no two assets of an app and its plugins share one. An asset of a plugin takes an id the same way in the content of the plugin. Paths stay the API: an id is what a saved reference keeps.

The tooling joins the ids of the app and its plugins into the index `haylen-asset-ids.json` of the package, in the import cache of the app, whenever the app builds, runs, serves or makes a release, and the development server writes it again as soon as a file `.id` changes, moves or goes away. An id names the file that the package carries, so the id of an OpenEXR image names its KTX2 texture, and a file that a tool extension converts takes no id, since the package carries what the extension writes instead. Two assets with one id stop the build with the error `invalidAssetId` and a sentence that names both files, and so do an id that breaks the rule, a file `.id` without its asset and a file `.id` of a file that a tool extension converts. The package carries the index and leaves the files `.id` out, and a release keeps the index in its app domain. A folder that the desktop player runs directly holds no index, so an app that names its assets by ids runs through `haylen app run`.

Every function that takes the path of an asset takes the reference `id:<id>` too, such as `assets.load('id:hero')` and the options of components. A node that saves its components, through `node:save()`, `node:saveComponents()` or `component:save()`, writes the option of an asset that has an id as its reference, such as `{"texture": "id:hero"}`, for every property that its type marks `asset`, as [marks of a property](../core/types.md#marks-of-a-property) describe. So a prefab saved by an editor finds the asset after it moves. The texture of a sprite or a frame, the font of a text, the effect of particles and the sound of a 3D sound take ids this way.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

-- The file "content/units/tank.png.id" holds "tank".
local tree = nodes2d.tree(nodes.newWorld())
local tank = tree:add({components = {sprite2d = {texture = 'units/tank.png'}}})
print(tank:save().components.sprite2d.texture) -- id:tank
print(assets.locate('id:tank')) -- units/tank.png
```

## Preload groups

A preload group names assets that load together in the background, report their progress, stay in memory while the group holds them and leave together. A later `assets.load` of one of them returns the loaded asset at once. Assets of the group that are not on the device download first, in one request that takes the first half of the progress of the group, so a group needs no code for downloads. A group defines no delivery: it only says what decodes into memory together.

```json
{
    "groups": {
        "boot": ["ui/", "fonts/ui.ttf", "audio/ui/"],
        "menu": [
            "images/menu/",
            {"path": "audio/music/menu.ogg", "options": {"stream": true}}
        ],
        "gameplay": [
            "maps/level-01.tmj",
            "images/characters/",
            {"path": "sprites/hero.json", "type": "spriteAtlas2d"},
            "audio/effects/"
        ]
    }
}
```

```lua
-- The file `source/main.lua` defines the groups of `content/preload.json` once.
local assets = require('haylen.assets')
local scene = require('haylen.scene')

assets.defineGroups('preload.json')
scene.push(require('scenes.menu')())
```

```lua
-- The file `source/scenes/menu.lua`.
local assets = require('haylen.assets')
local haylen = require('haylen')

local Menu = haylen.class('Menu')

function Menu:load(context)
    context:preloadAsync({'boot', 'menu'}):await()
    self.background = assets.load('images/menu/background.png')
end

function Menu:unload()
    assets.unloadGroup('menu')
end

return Menu
```

The module returns a class, and the app pushes a new scene of it, so the background leaves with the scene. A scene that is the table of its module lives as long as the module, which `require` keeps for the whole app, and so does every asset in its fields.

The `boot` group stays loaded for the whole app, while the menu releases its own group when it unloads. The function `assets.unloadGroup` releases the hold of the group, so assets that nothing else holds leave memory, and the group stays defined for a later preload. The [assets reference](../lua-api/assets.md#preload-groups) lists the format of groups and every function and error.

A large 3D world has no single moment to load or unload its groups. Its [cells](../3d/world-cells.md#content-and-memory) name the groups they need instead, and load and unload them around the player.

## Scenes

The `load` hook of a scene runs before the scene enters, as a task that can await promises. The call `context:preloadAsync(groups)` loads groups as part of it. The load waits for every group, the progress of each group folds into the progress of the load that loading views show, and an asset that fails fails the load. With content that downloads, the same call first brings the assets of the groups that are not on the device. So a scene never knows whether its bytes shipped with the app, arrived earlier, came from a store or download now, as the [optional region](#an-optional-region) shows.

The function `scene.preloadAsync(scene, {parameters = parameters})` runs the `load` hook of a scene in the background without changing the stack. So the next area loads, and downloads what it lacks, while the player is still in the current one. A later `push` or `replace` of that scene is instant, or waits only for the rest of its load.

```lua
-- The file `source/scenes/map.lua`.
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')

local asia = require('scenes.asia')

local map = {}

function map:enter()
    haylen.spawn(function()
        local loaded, err = scene.preloadAsync(asia):await()
        if loaded == nil then
            log.warning('Asia could not load ahead of time: ' .. err)
        end
    end, {owner = self})
end

function map:travel()
    scene.replace(asia, {duration = 0.5})
end

return map
```

A failed download in a scene load fails the load like any asset that fails. The scene unloads and `sceneLoadFailed` is published with the message, which a listener that returns `true` takes for the app. So a scene that needs content shows its own message, such as an offline device, and offers to try again. The [scene reference](../lua-api/scene.md#sceneload) and the [lifecycle guide](../core/lifecycle.md#loading-preloading-and-errors) describe loads, preloads and their errors.

## Delivery

The delivery of an asset says when its encrypted bytes must be on the device. It never says when the asset is decoded into memory.

| Delivery | When the bytes reach the device |
| --- | --- |
| `required` | Before the app starts. They ship with the app, or the engine downloads them behind the update screen when the device lacks them. Every asset is required unless a rule of `haylen.json` says otherwise. |
| `prefetch` | In the background once the app runs, before anything asks for them, so a later load finds them on the device. The download yields to what the app loads, stops while the app is in the background, goes on when the network comes back and needs room on the device. |
| `onDemand` | Only when the app asks for the asset: through `assets.loadAsync`, a preload group, the `load` hook of a scene that preloads, or `content.prefetchAsync`. Once the bytes arrived they stay, and the asset behaves like a local one. |

What an asset names comes down with it. A map brings its tilesets, a `.gltf` file its buffers and images, a particle effect its includes, a `.terrain3d` file its heights and a `.tilemap3d` file its tileset with its models, whatever delivery those files have. So `assets.loadAsync`, a preload group and a scene that preloads finish only once the asset has all its files, and the app names the asset alone. A file that does not come down fails the load with the names of the asset and of the file. A synchronous load of an asset whose files are not on the device yet fails the same way as one of an asset that is not there itself.

A required asset stays on the disk until the app loads it. A prefetched asset costs storage and no memory until a load or a preload decodes it. A synchronous load never waits for the network, and every asynchronous path brings the asset first. Lua modules, `haylen.json` and plugins are always required and belong to the build of the app.

The `delivery` rules of the `content` section of `haylen.json` match asset paths, relative to `content/` or under the prefix `@<id>/` of the [content of a plugin](../platform/plugins.md#content-of-a-plugin), where `**` stands for any characters across folders, `*` for any characters inside one folder and `?` for one character. The suffix of a file matches in any case, so `*.png` also takes `Map.PNG`, and every other letter matches as it is. The first rule that matches an asset decides it. The key `updates.baseUrl` names the server that `content publish` fills, from which assets download. The [delivery settings](content.md#delivery) list every key with its default and its errors.

### An optional region

A large world keeps a region off the device until the player goes there.

```json
{
    "name": "Large World",
    "identifier": "com.example.largeworld",
    "version": "1.0.0",
    "category": "game",
    "content": {
        "updates": {"baseUrl": "https://content.example.com/large-world/", "channel": "stable"},
        "delivery": [
            {"match": "world/asia/**", "mode": "onDemand"},
            {"match": "cinematics/4k/**", "mode": "prefetch"}
        ]
    }
}
```

```json
{
    "groups": {
        "asia": ["world/asia/maps/", "world/asia/textures/", "world/asia/audio/"]
    }
}
```

```lua
-- The file `source/scenes/asia.lua`.
local assets = require('haylen.assets')

local asia = {}

function asia:load(context)
    context:preloadAsync('asia'):await()
end

function asia:unload()
    assets.unloadGroup('asia')
end

return asia
```

Every asset that no rule matches stays required. The release keeps the files of each delivery in shards of their own. So the app ships the shards of the required assets, and the shards of Asia and of the cinematics stay on the server. When the player reaches Asia and it is not on the device, `context:preloadAsync('asia')` does all the work:

1. It downloads the encrypted chunks that the device lacks, verifies them and keeps them in the local store.
2. It reads, decrypts, decompresses and decodes the assets.
3. It creates their GPU resources within the upload budget, and the load finishes.

An app without a server ships its whole release, every delivery included. So every asset is on the device, and the rules change only how its shards are grouped.

### Downloading without loading

The function [`content.prefetchAsync(group)`](../lua-api/content.md#contentprefetchasyncgrouporpaths-options) brings the bytes of a group, or of a list of assets, onto the device without decoding them. So the next area downloads while the player keeps playing, and it costs storage and no memory. A later preload of the group reads the bytes from the device at once and only decodes.

```lua
-- The file `source/scenes/europe.lua`.
local haylen = require('haylen')
local content = require('haylen.content')

local europe = {}

function europe:enter()
    haylen.spawn(function()
        local done, err = content.prefetchAsync('asia', {owner = self, onProgress = function(progress)
            self.asiaProgress = progress.receivedBytes / math.max(progress.totalBytes, 1)
        end}):await()
        if not done then
            print('Asia downloads when the player goes there: ' .. err)
        end
    end, {owner = self})
end

return europe
```

The function `content.isLocal(path)` tells whether every byte of an asset is on the device, so an app can show which regions are ready.

### Packs that stores install

A rule with `pack` instead of `mode` puts the matching assets into a pack: content that a store installs apart from the app, such as an expansion sold on its own. A pack never holds back the start, never downloads in the background and never comes with an update. Its assets are on the device once its store installed it.

```json
{
    "content": {
        "delivery": [{"match": "expansions/forest/**", "pack": "forest"}]
    }
}
```

The app loads the assets of a pack like any other asset, whichever store delivers it. The runtime finds the shards of an installed pack in `packs/` next to the executable or the bundle on Windows, Linux and macOS, and in every folder that `content.addPackFolder(path)` names while the app runs. A store that delivers packs on request plugs in through its native plugin with `content.addPackSource(fn)`. An asynchronous load of an asset of a pack that is not installed asks each source for the pack first.

An asset of a pack that no source delivers is unavailable. Then `assets.load` raises the error of an asset that is not on the device, and `assets.loadAsync` fails with `storeAssetUnavailable`, unless the app names a server, from which the asset downloads. The [packs](content.md#packs) section of the content guide describes the sources of packs, the asset packs of Google Play and the asset packs of Background Assets.

### Development

In development the app plays its folder and downloads nothing, and it has no updates. The delivery rules still apply: a `prefetch` or `onDemand` asset is not on the device until `assets.loadAsync`, a preload group or `content.prefetchAsync` brings it, which takes one frame. So a synchronous load of such an asset fails in development as it may in a release, where the prefetch may not have finished yet, and the mistake shows long before a release. The assets of packs are on the device in development.

## Streaming music

The option `stream = true` of a sound keeps only a reader of its file, so a track of any length plays in the same bounded memory. It works the same in a release: the reader decrypts and decompresses only the chunks around the cursor of each voice. So a streamed track never exists decrypted as a whole, in memory or on disk, as [streaming](content.md#streaming) describes.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local music = assets.load('audio/music/menu.ogg', 'sound', {stream = true})
audio.playMusic(music)
```

Preload groups take the same option, `{"path": "audio/music/menu.ogg", "options": {"stream": true}}`, so music loads as a stream behind a loading screen. The [audio guide](../audio/audio.md#sounds) compares decoded and streamed sounds.

## Models and textures of 3D

A 3D scene brings the largest files of an app, so they gain the most from the build and from the delivery rules. The build prepares them for the platform, and the app loads them by the same paths in development and in a release.

- **Models.** The engine reads glTF files. A model of another format, such as `.fbx`, becomes a GLB file when the app builds, and a profile of `models` welds, compresses and simplifies its meshes and cuts its animations, as [preparing a model](../3d/models.md#preparing-a-model) explains.
- **Textures.** A profile of `textures` encodes the images of the app and of its models into the compressed formats of the platform, as [encoding textures](../graphics/rendering.md#encoding-textures) explains. A phone then holds ASTC blocks and a desktop BC blocks, which stay compressed in the memory of the GPU.
- **Shaders.** Every build puts the shader packages of 3D into the package with the variants that the [features](../3d/rendering.md#features-of-3d) of the app keep, so an app that lists its features ships a smaller package. They belong to the app domain, so they ship with the app on every platform but the web, where a page downloads their code [in the language of its graphics API alone](content.md#the-web).

A delivery rule that names the folder of a model covers the buffers and images beside a `.gltf` file too, and a load of the model brings them all. The next example prepares every model, encodes its images and downloads the models of a second city only when the app asks for them:

```json
{
  "textures": {
    "profiles": {"surfaces": {"formats": {"ios": ["astc", "none"], "windows": ["bc", "none"]}, "mipmaps": true}}
  },
  "models": {
    "profiles": {"city": {"weld": true, "optimize": true, "compress": "meshopt", "levels": [0.5, 0.2], "textures": "surfaces"}},
    "rules": [{"match": "models/**", "profile": "city"}]
  },
  "content": {
    "delivery": [{"match": "models/harbor-city/**", "mode": "onDemand"}]
  }
}
```

The scene loads the model in the background, since a model decodes for longer than a frame, and places it once it arrived:

```lua
local assets = require('haylen.assets')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local harbor, message = assets.loadAsync('models/harbor-city/harbor.glb', nil, {owner = self}):await()
        if not harbor then
            error(message)
        end
        harbor:instantiate(nodes3d.tree(scene.world(self)))
    end,
})
```

## Caches and memory

Several layers keep content, and each one lives in another place.

| Layer | What it holds | Where | Lifetime |
| --- | --- | --- | --- |
| Asset cache | Decoded assets by type, path and options, so a second load of the same asset returns the same object. | Memory. | While anything holds the asset, such as a Lua variable, another asset or a preload group. The cache holds only weak references. |
| GPU resources | The textures, buffers and atlases of decoded assets. | The GPU. | Released with the last holder of their asset, and destroyed by the device after the frame is submitted. |
| Release reading | The decrypted catalogs of both domains, the decrypted indexes of at most 16 open shards of each manifest, and the last decrypted chunk of each open file reader, at most 4 MiB. | Memory. | Catalogs for the whole run, shard indexes while their shards stay among the 16 used last, and a chunk until the reader moves on or ends, when it is wiped. |
| Shards of the app | The encrypted shards that ship with the app, or that a store installed as packs. | The disk, inside the app or next to it. | As long as the app is installed. |
| Local content store | The encrypted records that downloads brought, sealed as they arrived, with signed manifests and encrypted shard indexes. | The disk, in a folder of the app apart from its saves, as the [local store](content.md#local-store) lists per platform. | Until no retained content uses them, when the next start collects them. |
| Browser store | The local store of a web page, with the records that it read in. | The private file system of the origin, and memory for the records that a visit read in. | The required content stays in memory for the whole visit, and other records within 64 MiB, the ones read least recently going first. The files stay until the browser clears them. |
| Build cache | Sealed records of earlier builds. | `build/apps/<app>-<hash>/content-cache/` of the build machine. | Until deleted, which only costs time. |

When the platform reports low memory, the engine removes the cache entries of assets that nothing holds, whose memory was already freed with their last holder. Then it publishes `appLowMemory`, which is the moment for the app to unload preload groups that it can load again. The encrypted bytes on the disk are untouched, since they take storage and no memory, and the memory of the release reading stays within its bounds.

Storage is a separate matter. The system may clear the store of tvOS, which lives in `Caches`, and a browser may clear the store of a page. The next load of an asset whose bytes went then downloads them again, and required content downloads behind the update screen at the next start.

## Platforms and stores

Every platform ships the same protected release, built for its profile, and the code of the app never branches on the platform or the store.

| Platform | What ships | How content arrives later |
| --- | --- | --- |
| Apple | The release in `app/` of the bundle resources, and the bootstrap compiled into the app. | From the server of `updates.baseUrl`. On macOS also from `packs/` next to the bundle. On iOS and tvOS 26 and later, the named packs come from the asset packs of Background Assets that the App Store hosts, through a plugin such as `apple-background-assets`. |
| Android | The release in the assets of the APK or the App Bundle, with its shards uncompressed, a release too large for the base module of Google Play in install-time asset packs, and `libhaylen-app.so` with the bootstrap for every ABI. | From the server of `updates.baseUrl`, and the named packs from `fast-follow` and `on-demand` asset packs of Google Play, through a plugin such as `google-play-asset-delivery`. |
| Steam | The depot of the app with the executable or the bundle and its release, and a depot per pack. | Through SteamPipe, which updates changed files, and from the server of `updates.baseUrl` when the app names one. |
| Web | The runtime of the app for WebGPU and WebGL2 and the whole release in `app/` of the site. | By byte range from `app/` of the site, into the browser store. |

The release ships inside the app, only its required part when the app names a server. The named packs of the content may reach the app from a store. On Android, the asset packs of Google Play deliver them through a plugin that declares `android.assetPacks`, such as `google-play-asset-delivery`. On iOS, tvOS, visionOS and macOS 26 and later, Background Assets delivers them through a plugin such as `apple-background-assets`. Each downloads a pack with the install or when the app loads one of its assets, while older systems take the pack from the content server.

Stores limit the size of an app, and the release builds follow those limits on their own. An Apple release build warns when it passes the 4 GB uncompressed that the App Store accepts for iOS and tvOS apps. An Android release whose shards do not fit next to the code in the 500 MB of the base module of Google Play moves its content shards into install-time asset packs. The [distribution guide](../tools/distribution.md) describes every limit of the stores. Content beyond them goes on the content server with `onDemand` or `prefetch` rules, or into packs.

### Apple

```sh
haylen app build ~/apps/my-game --target ios --config Release
```

The Apple backend writes the release of the `apple` profile and the bootstrap `HaylenBootstrap.cpp` into the Xcode project that it generates in the build folder of the product, then builds and verifies the app. Every Apple target, iOS, tvOS, visionOS, Mac Catalyst and macOS, ships the same release, since they share the profile.

```text
MyGame.app/
  MyGame                       The executable, with the bootstrap of the app compiled in.
  app/app.hmanifest            The signed manifest of the app domain.
  app/content.hmanifest        The signed manifest of the content domain.
  app/<id>.hpak                The shards that ship: all of them, or for an app with a server those of the app domain and the required assets.
```

On macOS the release sits in `Contents/Resources/app/`. The app plays it from the bundle and keeps its downloads in `Application Support/<identifier>-content`, or in `Caches/<identifier>-content` on tvOS. On macOS it reads packs from `packs/` next to the bundle.

An app with a plugin that delivers its named packs from the App Store, such as `apple-background-assets`, also gets an asset pack of Background Assets for each pack. The developer uploads those to App Store Connect with the build. The plugin adds the downloader extension, the App Group and the keys of the `Info.plist` that the system needs.

```text
build/apps/my-game-1a2b3c4d/ios-release/products/asset-packs/
  chapter-2.aar                The pack "chapter-2", which downloads when the app loads one of its assets.
  intro.music.aar              The pack "intro.music", which the plugin lists in "prefetch" and downloads with the install.
MyGame.app/Extensions/Downloads.appex   The downloader extension of the plugin.
```

### Google Play

```sh
haylen app sign ~/apps/my-game --target android
haylen app run ~/apps/my-game --target android --config Release
haylen app package ~/apps/my-game --target android --format bundle
```

The command `app run` builds, verifies and installs the release APK, signed with the upload key that `app sign` created. The Android backend writes the release of the `android` profile into `app/src/main/assets/app/` of the Gradle project that it generates, and the external native build of Gradle compiles the library of the app with the bootstrap for the ABI of the device that the run plays on, or for every ABI of the build of `app build` and `app package`. The command `app package` with the format `bundle` copies the App Bundle for Google Play into `dist/` of the app.

```text
assets/app/app.hmanifest       The signed manifest of the app domain.
assets/app/content.hmanifest   The signed manifest of the content domain.
assets/app/<id>.hpak           The shards that ship, stored uncompressed, which the runtime reads in place.
assets/haylen-plugins.json     The plugins with an Android part and their values.
lib/<abi>/libhaylen-app.so     The Lua player with the bootstrap of the app, without symbols.
```

The generated project keeps `noCompress` of `hpak`, which the verification of a release build checks, and downloads stay in `no_backup/<identifier>-content` of the data folder of the app. Haylen picks the asset packs on its own, so you never split the release by hand.

```text
asset-packs/haylencontent1/src/main/assets/app/<id>.hpak   The content shards of a release larger than the share of the base module that the code leaves it, 384 MiB, in install-time asset packs of at most 1 GiB, which install with the app.
asset-packs/chapter_2/src/main/assets/<id>.hpak            The pack "chapter-2" as an on-demand asset pack, with a plugin that declares "android.assetPacks", such as "google-play-asset-delivery".
asset-packs/intro_music/src/main/assets/<id>.hpak          The pack "intro.music" as a fast-follow asset pack, which the plugin lists in "fastFollow".
```

The manifests and the shards of the app domain, the code of the app, always stay in the base module. The shards of Android releases aim for 256 MiB, so each fits its pack, and the App Bundle holds every pack. The command `app run` installs a release with install-time packs from the universal APK of the bundle. It installs a release with packs that Google Play delivers later with bundletool, in the local testing mode of Google Play, which `app package` with the format `apks` also does, as the [distribution guide](../tools/distribution.md) describes. The folders `<pack>/assets/` of the App Bundle show what each pack holds.

### Steam

```sh
haylen app package ~/apps/my-game --target windows --format steam --option appId=1000 --option depots=windows=1001 --option depots=forest=1002 --option branch=beta -o ~/apps/my-game/steam
steamcmd +login <account> +run_app_build ~/apps/my-game/steam/scripts/app-build.vdf +quit
```

The command builds the release on a machine of the target, `windows` or `linux`, verifies it and lays out the depots. Each depot needs its ID from Steamworks, with the platform as one name and each pack as another. The option `branch` sets the branch that the build goes live on, such as `beta` for testers.

```text
~/apps/my-game/steam/
  content/windows/my-game.exe              The executable of the app with its bootstrap.
  content/windows/app/app.hmanifest
  content/windows/app/content.hmanifest
  content/windows/app/<id>.hpak            The shards that ship: every one but those of packs, or for an app with a server those of the app domain and the required assets.
  content/forest/packs/<id>.hpak           The depot of the pack "forest", which installs into packs/ next to the executable.
  scripts/app-build.vdf
  scripts/depot-build-1001.vdf
  scripts/depot-build-1002.vdf
```

An app without a content server ships its whole release except its packs in the depot of the app. So Steam delivers all of its content, and the app needs no server of its own. An update is a new build. The release reuses the shards of the release before it and keeps every unchanged shard byte for byte under the same name. So SteamPipe uploads and downloads only the shards that changed and the two manifests, and a new build may carry new Lua bytecode, since the code belongs to the build. A player who does not own a pack never receives its depot.

### Web

```sh
haylen app build ~/apps/my-game --target web --config Release
haylen app run ~/apps/my-game --target web --config Release
```

The command `app build` makes the site in `build/apps/<app>-<hash>/web-release/products/`, and `app run` serves it on this machine with byte ranges, as a content delivery network does. The site holds the runtime of the app, linked with the bootstrap of the app, and the release in `app/`.

```text
index.html, loader.js, loader.css, config.json, headers.json, manifest.webmanifest, haylen-plugins.json, splash.png
haylen.js, haylen.wasm, haylen-audio-worklet.js, haylen-content-store.js, haylen-page.js, haylen-worker.js, haylen-splash.css, haylen-splash.js
app/app.hmanifest
app/content.hmanifest
app/<id>.hpak                  Every shard of the release.
plugins/<id>/                  The web module of every plugin of the app.
licenses/                      The licenses of what the site links.
```

The site holds no `app.zip`, no `source/`, no `content/` and no Lua text. The page downloads only what the app needs, by byte range from `app/`, so the page of a large game whose [delivery rules](#delivery) let most of its content come later starts after a download of a few megabytes, as [the web](content.md#the-web) section of the content guide explains. The server serves `app/` by byte range with a strong `ETag` as [serving a release](content.md#serving-a-release) describes with the cache lifetimes and the order of an upload.

## Updates

An app updates its content in two ways.

- A new build of the app through its store ships a new release. That release reuses the shards of the release before it, so the patch of a store that compares files holds only the shards that changed.
- An app that names a server in `content.updates` also takes new content from its channel without a new build. When updates are on, it checks the channel when it starts, downloads newer content in the background and plays it from the next start, or at once with `content.apply()`. A web page whose browser keeps no files for it only checks, since the next visit would find nothing of the update, and [the content store of the browser](content.md#the-content-store-of-the-browser) tells how the app plays it in the same visit. A channel publishes only the content domain, so new Lua code always comes with a new build.

```sh
# Keep the release that shipped, to compare later releases with it.
cp -R build/apps/my-game-1a2b3c4d/release/android ~/releases/my-game-1.0.0-android

# After changing assets, build the release again and see what an installed app downloads.
haylen content build ~/apps/my-game --target android
haylen content diff ~/apps/my-game ~/releases/my-game-1.0.0-android build/apps/my-game-1a2b3c4d/release/android

# Publish the next generation of the channel into the publication tree, then remove what no channel and no release of the app reaches.
haylen content publish ~/apps/my-game --target android --channel production --output ~/cdn/my-game
haylen content compact ~/apps/my-game ~/cdn/my-game --keep 2
```

The command `content diff` shows what changed between two releases. Here a small app changed one line of a data file and made its 2 MiB track load on demand:

```text
The app domain adds 1 chunks of 642 bytes, reuses 1 chunks of 2231 bytes and drops 1 chunks of 487 bytes, with 1 new shards and 0 added, 1 changed and 0 removed files.
  Changed "haylen.json".
The content domain adds 1 chunks of 15 bytes, reuses 3 chunks of 2158815 bytes and drops 1 chunks of 15 bytes, with 1 new shards and 0 added, 1 changed and 0 removed files.
  Changed "content/data/levels.json".
  Delivered "content/music/theme.ogg" as "onDemand" instead of "required".
An app that holds the earlier release downloads about 2604 bytes to reach the later one.
```

The second build kept both shards of the first one byte for byte, the 2 MiB shard of the track among them. It added a shard of 367 bytes for the new data file and one of 656 bytes for the new `haylen.json`. So a store that patches files by their bytes, such as Steam, ships only the two small shards and the manifests. The track kept its record where it was, and its new delivery lives in the catalog, so nothing of it downloads again.

The command `content publish` adds the next generation to the channel and moves the channel pointer last, as [publication trees](content.md#publication-trees) describes. Upload the tree to the server with any tool that copies files, the packs and manifests before `channels/`, so no app reads a pointer to files that are not there yet. An installed app downloads only the chunks it lacks, verifies every one, and switches to the new content as one transaction. So an interrupted update leaves the content that it plays as it was, as [updates](content.md#updates) describes. An app with `enabled` set to `false` checks, downloads and applies updates itself with [`haylen.content`](../lua-api/content.md#updates).

## Inspecting a release

```sh
haylen content build ~/apps/my-game --target ios
haylen content verify ~/apps/my-game --target ios
haylen content inspect ~/apps/my-game --target ios
haylen content inspect ~/apps/my-game --target ios --chunks
haylen app run ~/apps/my-game --target ios-simulator --config Release
haylen app verify ~/apps/my-game --target ios-simulator --config Release
```

The commands `content verify` and `content inspect` check a release and list what it holds, as [the content tool](content.md#the-content-tool) describes. The command `app verify --config Release` inspects the last release build of a target. It fails when the built app holds a `.lua` file, the index of a development package, a file of the package as it is under any name, other files in the release folder than manifests and shards, symbol files, or a key of the app in any form. The commands `app build`, `app run` and `app package` make the same inspection after every release build, and `app run` stops before it launches. So a continuous integration job that runs `app build --config Release` proves that no raw `source/` or `content/` ships.

## Keys

The keys of an app live in its key folder on the machine that builds it, never in a repository, a project or a build folder. The folder holds the content keys that encrypt and the signing key that signs, and only its owner can read it. The [key folders](content.md#key-folders) section of the content guide gives its place on each system and lists its files.

The first release build creates the keys and warns that the folder needs a backup. Every later release and update of the app must be built with the same keys, or the installed apps cannot read it. Back the folder up as a secret, such as in an encrypted archive or a password manager. The command `haylen content keys <app>` shows its key IDs and its public key without printing a key. The command `haylen content keys <app> --rotate` adds a content key for later builds, while the earlier keys stay for the content that installed apps hold.

Continuous integration receives a copy of the key folders as a secret and names their parent folder with `HAYLEN_KEYS_DIR`. There the tooling never creates keys, so a missing folder stops the build instead of producing a release that no installed app can read.

```yaml
env:
  HAYLEN_KEYS_DIR: ${{ runner.temp }}/haylen-keys
steps:
  - run: |
      mkdir -p "$HAYLEN_KEYS_DIR"
      echo "${{ secrets.HAYLEN_CONTENT_KEYS }}" | base64 --decode | tar -x -C "$HAYLEN_KEYS_DIR"
  - run: ./haylen sdk build --target linux
  - run: ./haylen app build my-game --target linux --config Release
```

On a Mac, the command `tar -c -C ~/Library/Application\ Support/Haylen/keys com.example.mygame | base64` prints the text of that secret. A release build compiles the content keys into the binary of the app, sealed so that the binary never holds them in plain form. No key sits in a resource, a manifest or `haylen.json`, as [keys in the app](content.md#keys-in-the-app) describes.

## Performance

Protection adds work to every read of a release, and that work runs where the read runs. For each chunk of a file, the read authenticates and decrypts the record, decompresses it when it was compressed, and checks its digest against the catalog. Asynchronous loads, preload groups and scene loads do this work on the I/O pool and decode on the task pool. So the frame thread only creates GPU resources within its upload budget. The synchronous calls `assets.load`, `assets.json`, `assets.text`, `assets.bytes` and `require` do the work on the frame thread, like the read they make in development, so large assets load asynchronously.

A load reads only the chunks of its file, never a whole shard, and reads in order decrypt each chunk once. A small read at a random place costs the whole chunk that holds it. The [performance](content.md#performance) section of the content guide lists the measurements of `haylen engine bench --suite content`.

The release also saves work:

- Lua modules load as bytecode without being parsed, about three times faster than from their text.
- Chunks that several files share are stored once.
- Compression makes shards and downloads smaller where the bytes compress.
- An update downloads only the chunks that changed, and the range planner joins many small records into few requests.

A release stores every asset of the package with the bytes it has there and converts only the Lua modules. The tooling prepares shaders, models and textures before, for development and for a release alike. So a map, an image or a model decodes in a release exactly as in development. A streamed sound reads only the chunks around the cursor of each voice, as [streaming music](#streaming-music) describes.

## Errors in a release

The bytecode of a release keeps its debug information, so an error reads as in development. The error shows the message, the module, its line and the names of locals, such as `attempt to index a nil value (local 'enemy')` in `source/scenes/level.lua`, and the stack of the failing call. The error screen of a release shows them without the excerpt of source lines, since a release holds no Lua text. A web page receives the same report in `Module.haylen.onError`, as [errors and stack traces](../core/lua.md#errors-and-stack-traces) describes.

## Security

A release keeps the files of an app away from the common ways of taking them: browsing a bundle or an APK, extracting it with archive tools, copying its images, data and scripts, crawling named assets, and changing content without the signing key. It does not protect against someone who controls the device and reads memory or the binary. Each app has its own keys, so recovering them exposes only that app. The [security](content.md#security) section of the content guide draws the exact line.

## From C++

C++ code reaches the same loading through the engine.

- The call `engine.getAssets()` returns the `assets::Manager`, with `load`, `loadAsync`, `defineGroups`, `preload`, `unloadGroup` and `setUploadBudget`. The typed `load<T>` hands out the value of the asset type, such as `assets.load<graphics::Texture>("texture", "images/hero.png")`. The typed `loadAsync<T>` returns an `assets::Handle<T>`, which tells the `LoadState` of the load with `getState()`, hands out the asset with `get()` or the reason it failed with `getError()`, and calls back once the load ends with `onDone(callback, owner)`, which returns a `Connection`. A handle holds the asset while it lives, and the load is given up once its last handle goes before it ends, so no callback runs and nothing stays in the cache. The `cancellation` of its options is the lifetime of an owner whose end fails the handle with `LoadError::Problem::Cancelled` on the frame thread as soon as it ends, through `Lifetime::onEnd`, even while the asset still decodes on the pool, and the decoded asset is then given up. A plugin adds a type of its own with `addType(type, owner)`, whose `assets::Manager::Type<T, Decoded, Resource>` decodes a file into `Decoded` on a worker, makes the `Resource` that the cache keeps from it on the frame thread with `finalize` and hands out `T` with `view`, such as a `graphics::Texture` around its `graphics::TextureResource`, so a reload that changes the resource in place reaches every value that a load handed out. A type names the assets it needs with `dependencies`, such as the image of an atlas, which load through the cache before `finalize` takes them with `load<T>`. A type names its options in `options`, and the manager refuses any other key with `Unknown option "<key>".` before the type sees it, while no type may name `owner` or `cancel`, which every load keeps for itself. The options that only refuse a file, such as the most bytes that it may hold, stand in `guards` too, so loads that differ in them alone share the asset. A plugin changes how a type of another plugin loads with `replaceType(type, owner)`, which names the type it replaces, makes the same kind of value and ends with its owner. A decoder reads the files beside its own through the `package` of its `Request`, and the manager brings the ones that are not on the device and decodes again, as many times as the files name new ones. A decoder that knows several of its files early names them with `request.expect(paths)` before it reads the first one, so they come down in one download, and it leaves the `bytes` of the request as they are, since it may run again. A tool that reads a file with code of its own instead of an asset type takes the same path with `readAsync<T>(path, read, callback, owner)`, whose function `read` runs on the I/O pool and returns a `std::shared_ptr<T>`, and whose callback runs on the frame thread with the `core::Result` of it or of the `LoadError`. Files that no asset names come down with `acquireAsync(paths, callback)`, which calls back on the frame thread with a `core::Result<void, LoadError>` once every file is on the device or one did not come down, and at once when they are there already, and a synchronous reader guards each file with `requireLocal(path)`, which throws for a file that is not on the device yet. Scripts reach each of these through `haylen.assets`, and a script adds an asset type of its own with `assets.addType`, whose function makes the value of an asset on the frame thread from the bytes that the manager read on the I/O pool, as the [reference](../lua-api/assets.md#asset-types-of-scripts) describes.

```cpp
const haylen::assets::Handle<haylen::graphics::Texture> hero = engine.getAssets().loadAsync<haylen::graphics::Texture>("texture", "images/hero.png", {.cancellation = level.getLifetime()});
hero.onDone([this](const haylen::assets::Handle<haylen::graphics::Texture>& done) {
    if (done.getState() == haylen::assets::LoadState::Ready) {
        sprite.texture = done.get();
    }
}, lifetime.getLifetime());
```

- The typed `decode<T>(type, name, bytes, options)` makes an asset from bytes of the app at once and `decodeAsync<T>(type, name, bytes, {options, cancellation})` in the background with an `assets::Handle<T>`, through the decoder and the finalizer of the type, with the files it names loaded through the cache and the asset itself outside the cache and its events.

- A load that fails throws an `assets::LoadError`, whose `getProblem()` tells why: `UnknownType`, `OtherKind`, `Options`, `Missing`, `NotLocal`, `Download`, `Unreadable`, `Creation`, `TypeRemoved` or `Cancelled`. Its message names the asset and says what to do.

```cpp
try {
    hero = engine.getAssets().load<haylen::graphics::Texture>("texture", "images/hero.png");
} catch (const haylen::assets::LoadError& failure) {
    if (failure.getProblem() != haylen::assets::LoadError::Problem::Missing) {
        throw;
    }
}
```

- The load hook of a C++ scene preloads groups with `core::SceneLoad::preload`, and `engine.getService<haylen::core::SceneManager>()` preloads scenes with `SceneManager::preload`.
- The call `engine.getContent()` returns the `content::ContentManager`, with `isLocal`, `acquire`, `addPackFolder`, `addPackSource`, `check`, `download` and `apply`, as [the content manager](content.md#the-content-manager) describes. A plugin brings the downloads through a network of its own by providing the service `haylen.content.Transport`, as [a transport of a plugin](content.md#a-transport-of-a-plugin) describes.
- The assets learn which files are on the device from an `assets::Source`, whose `isLocal(path)` answers on the frame thread and whose `acquire(paths, progress, done)` brings the others and calls `progress` with the share brought and then `done` once with a `core::Result<void>`, whose failure says why a file did not come down, both on the frame thread through the event loop. The content plugin adds the source of the content manager with `addSource(source, owner)`, which returns a `Connection`. The last source added whose connection and owner live answers, so a plugin that brings the content of the app from somewhere else adds its own, and once it ends the source before it answers again. Without a source, as in an app that leaves out the plugin `haylen.content`, every file is on the device. A script adds a source with [`assets.addSource`](../lua-api/assets.md#assetsaddsourcesource-options).

```cpp
// The server of the app downloads the files of its catalog and calls back through the event loop.
class CatalogFiles final : public haylen::assets::Source {
  public:
    explicit CatalogFiles(CatalogServer& catalogServer) : server(catalogServer) {}

    bool isLocal(std::string_view path) const override {
        return !path.starts_with("catalog/") || server.isDownloaded(path);
    }

    void acquire(std::vector<std::string> paths, Progress progress, Completion done) override {
        server.download(std::move(paths), std::move(progress), std::move(done));
    }

  private:
    CatalogServer& server;
};

void CatalogPlugin::start(haylen::core::Engine& engine) {
    engine.getAssets().addSource(std::make_shared<CatalogFiles>(server), getLifetime());
}
```
