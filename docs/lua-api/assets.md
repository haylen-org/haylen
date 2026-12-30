# 📖 `haylen.assets`

The module `haylen.assets` loads the files of the app package: textures, fonts, shaders, sounds, JSON data, sprite atlases, particle effects, Tiled maps and more. Use it to load an asset at once, to load one in the background with a promise, and to preload named groups of assets behind a loading screen. The [loading guide](../content/loading.md) explains how these loads work with autoloads, scenes, content that downloads and the caches of a release.

```lua
local assets = require('haylen.assets')
```

## Functions

### Paths

Every path is relative to the `content/` folder of the app package and never includes the `content/` prefix. So the file `content/images/hero.png` loads as `'images/hero.png'`. Slashes and backslashes both separate folders.

A path may also be an address, whose scheme names the file system that reads the file:

| Scheme | Files |
| --- | --- |
| `storage` | The files that the app keeps in its [storage](storage.md#addresses), such as `'storage://podcasts/12.mp3'`. |
| `http`, `https` | The files of a server, which only an asynchronous load reads, as [file systems of plugins](../core/architecture.md#file-systems-of-plugins) describes. |
| Any other | The files of a [file system of a plugin](../core/architecture.md#file-systems-of-plugins), such as `'picked://shots/12'` for a picture that the person picked, which the plugin reads as it is. |

- An absolute path raises `The path "<path>" must be relative.`.
- A `..` segment that leaves the folder raises `The path "<path>" must stay inside its root folder.`.
- An empty path raises `An asset path cannot be empty.`.
- A missing file raises `The package file "<file>" was not found.`.
- An address whose scheme no file system reads raises `No file system reads the address "<address>". Add the plugin that reads the addresses of "<scheme>".`.

A path may also be the reference `'id:<id>'` of an asset that has an id, which stays the same when the asset moves, as [asset ids](../content/loading.md#asset-ids) describe. Every function that takes a path takes a reference too, so `assets.texture('id:hero')` loads the texture that has the id `hero` wherever it lies.

- An id that no asset has raises `No asset of the app has the id "<id>". Give the asset that id in a file "<asset>.id" beside it, and run the app with "haylen app run".`.

#### assets.locate(path)

Returns the path of the asset that a path or a reference names, normalized as the engine reads it, such as `'images/hero.png'` for `'id:hero'` and for `'images/./hero.png'`.

#### assets.findId(path)

Returns the id of the asset at a path or a reference, or `nil` for an asset without an id.

#### assets.findPath(id)

Returns the path of the asset that has the id, without the `id:` in front, or `nil` for an id that no asset has.

```lua
local assets = require('haylen.assets')

print(assets.locate('id:hero')) -- images/hero.png
print(assets.findId('images/hero.png')) -- hero
print(assets.findPath('hero')) -- images/hero.png
```

### Asset types

The file extension picks the asset type, and the type decides what Lua receives. Extensions match without regard to case. Options are tables whose keys each type checks. Unknown keys raise `Unknown option "<key>".`, and options that are not a table raise a `bad argument` error.

| Type | Extensions | Lua value | Options |
| --- | --- | --- | --- |
| `texture` | `.png`, `.jpg`, `.jpeg`, `.webp`, `.tga`, `.bmp`, `.gif`, `.hdr`, `.ktx2` | Texture from [`haylen.graphics`](graphics.md). | The option `filter` is `'linear'`, `'nearest'` or `'pixelArt'`, by default the one that `graphics.textureFilter` of [`haylen.json`](../reference/haylen-json.md#content-native-libraries-the-engine-and-plugins) names, or `'linear'`, and `minFilter` and `mipFilter` replace it for a texture drawn smaller than its size and between its mipmaps. The option `wrap` is `'clamp'` (default), `'repeat'`, `'mirror'` or `'border'` on every axis, and `wrapU`, `wrapV` and `wrapW` replace it on one axis. The option `mipmaps` is `true` or `false`, and by default `true` where the texture drawn smaller than its size takes the `'linear'` filter and `false` with `'nearest'`. The options `anisotropy`, `lodBias`, `minLod`, `maxLod` and `borderColor` sample as the [texture options](graphics.md#graphicsnewtexturewidth-height-options) say. The option `colorSpace` is `'srgb'` (default), `'displayP3'`, whose colors become half floats of sRGB on the worker thread that decodes the image, or `'linear'` for data such as normals. A Radiance `.hdr` file keeps its linear light of high dynamic range as half floats, with mipmaps that average the light, so it takes only `'linear'`, its default, such as the panorama of the sky of an [environment](lighting3d.md), while the other color spaces raise `A texture of an image of high dynamic range holds linear light, so its color space is "linear".`, as an image of high dynamic range of the format of a plugin does. A KTX2 file brings its own kind of texture, a flat texture, an array, a cube, an array of cubes or a volume, in its own format, a format of 8, 16 or 32 bits for each channel or of BC, ETC2, EAC or ASTC blocks, with the mip levels it holds as they are or supercompressed with Zstandard, so the GPU takes them without a decode. Its color space is `'srgb'` for a format of sRGB, whose colors reach the shaders encoded as those of a PNG image do, and `'linear'` for the others unless the option names another. A file of one level whose option `mipmaps` is `true` takes the others from the GPU. A file in a format that the GPU makes no mipmaps of, such as any format of blocks, draws with its one level alone and without `anisotropy`. A file may lie at the path of an image, since the build of an app encodes the images of the [profiles of textures](../graphics/rendering.md#encoding-textures) in place. The option `stream = true` makes a KTX2 file ready with its small levels and [loads the larger ones](../graphics/rendering.md#streaming-the-levels-of-a-texture) while the app draws it, within a budget of memory, with every filter unless `mipmaps = false` turns its levels off, and takes neither `minLod` nor `maxLod`. A file that the device cannot sample, such as BC blocks on a phone, raises the sentence of [`graphics.newTexture`](graphics.md#graphicsnewtexturewidth-height-options). The files of a format that a plugin decodes load as textures too, and their extensions join the list through `assets.addExtensions`. |
| `font` | `.ttf`, `.otf`, `.ttc` | Font from [`haylen.text`](text.md#font). | The option `bakeSize` is the em size that the glyphs are baked at in the distance field atlas (default `48`). The option `spread` is how far the distance field reaches past a glyph, in pixels at the bake size (default `8`). The option `atlasSize` is the starting side of a page of the glyph atlas in pixels, which rounds up to a power of two and grows as new glyphs are used (default `512`). The option `face` is the index from 0 of the face that a collection, a `.ttc` file, holds (default `0`). The files of a [font format of a plugin](../graphics/text.md#font-formats-of-plugins) load as fonts too, and their extensions join the list through `assets.addExtensions`. |
| `bitmapFont` | `.fnt` | Bitmap Font from a BMFont file in its text or binary format, whose page images sit next to it. | The `filter` and `wrap` of its page textures. |
| `gridFont` | None, so load an image with the type `'gridFont'` | Bitmap Font from an image of equal cells. | The options `characters`, `cellWidth` and `cellHeight`, which it needs, and `spacing`, `margin`, `advance`, `lineHeight` and `baseline`, like `text.newGridFont` from [`haylen.text`](text.md#font), plus the `filter` and `wrap` of its texture. |
| `fontFamily` | `.fontfamily` | A [`FontFamily`](text.md#fontfamily) from a JSON file whose keys are those of [`text.newFontFamily`](text.md#textnewfontfamilyfaces) with the path of a font in place of each font, as [font family files](text.md#font-family-files) describes. Its fonts load as the `font` and `bitmapFont` assets of their files. | None. |
| `shader` | `.shader` | Shader from [`haylen.graphics`](graphics.md), compiled by the tooling as the [shader guide](../graphics/shaders.md) explains. | None. |
| `colorLut` | `.cube`, `.3dl`, and an image loaded with the type `'colorLut'` | A volume Texture from [`haylen.graphics`](graphics.md) of a table of colors that grades the colors of a screen, which the `grading.lut` of the [post chain](graphics3d.md#the-post-chain) of a 3D camera takes. An image is a strip of square tiles, one for each step of blue from left to right, whose columns step red from the left and whose rows step green from the top. A table holds 2 to 128 steps on each axis, and a `.cube` file whose domain is not 0 to 1 does not read. | None. |
| `vectorImage` | `.svg` | VectorImage from [`haylen.graphics`](graphics.md#vectorimage), an SVG document that draws sharp at any size. The files of a [format of a plugin](../2d/graphics.md#vector-formats-of-plugins) load as this type too. | None. |
| `video` | `.mp4`, `.m4v`, `.mov`, `.webm` | A [`VideoFile`](video.md#videofile) that [`video.load`](video.md#videoloadfile-options) plays. The file streams as a video plays it, so its load reads nothing of it. | None. |
| `json` | `.json` | A plain Lua table, with objects as tables with string keys and arrays as sequences. | None. |
| `catalog` | None, so load a language file with the type `'catalog'` | A table with the `language` that the file is named after, in its canonical form, and its `texts`, the table that [`localization.addTexts`](localization.md#localizationaddtextslanguage-texts-options) takes. The language files of a folder that [`haylen.localization`](localization.md) loads are these assets. | None. |
| `theme` | None, so load a [theme file](ui.md#theme-files) with the type `'theme'` | The name of the theme, which the load registers with the [UI](ui.md) on top of its base, as [`ui.loadTheme`](ui.md#uiloadthemepath-options) does. The images of its surfaces and its font files load first, as assets of their own, and a changed file builds the theme again while something holds the asset. | The option `base` names the registered theme that the file starts from (default `'dark'`). |
| `sound` | `.wav`, `.ogg`, `.mp3`, `.flac`, and the extensions of the [formats of plugins](../audio/audio.md#sound-formats-of-plugins) | Sound from [`haylen.audio`](audio.md). | The option `stream` reads the file in ranges while it plays instead of decoding it whole (default `false`). |
| `hrtfSet` | `.hrtf` | An [`HrtfSet`](audio.md#hrtfset) from [`haylen.audio`](audio.md), the responses of the ears of a head that [`audio.setHrtfSet`](audio.md#binaural-sound) gives the binaural voices, read and checked on a worker thread. | None. |
| `image` | None, so load it with the type `'image'` | An `Image` of pixels on the CPU from [`haylen.graphics`](graphics.md#image). | None. |
| `spriteAtlas2d` | None, so load it with the type `'spriteAtlas2d'` | A `SpriteAtlas2D` from [`haylen.animation2d`](animation2d.md). | The `filter`, `wrap` and `mipmaps` of its texture. |
| `stateGraph` | `.animgraph`, and a JSON file loaded with the type `'stateGraph'` | A [`StateGraph`](animation.md#stategraph) from [`haylen.animation`](animation.md), a [state graph description](animation.md#state-graph-descriptions) checked once, which every load of the file shares. A changed file reloads in place, and the players of the graph follow it, as [reloading a graph](../core/animation.md#reloading-a-graph) explains. | None. |
| `timeline3d` | `.timeline` | A [`Timeline3D`](animation3d.md#timeline3d) from [`haylen.animation3d`](animation3d.md), a cinema sequence of clips, camera cuts, sounds, events and keys over nodes, checked once, which every load of the file shares. A changed file reloads in place, and the players of the sequence move to it at the time they reached. | None. |
| `skeleton2d` | `.skeleton2d` | A `Skeleton2D` from [`haylen.animation2d`](animation2d.md#skeleton-files), with the atlas that the file names. | The `filter`, `wrap` and `mipmaps` of its atlas texture. |
| `prefab` | `.prefab` | `Prefab` from [`haylen.nodes`](nodes.md#prefab), a description of nodes of either dimension, checked on a worker thread. The prefabs and the models that it names load before it. | None. |
| `particles2d` | `.particles2d` | A particle effect for `particles2d.newEmitter()` and `particles2d.newSystem()` from [`haylen.particles2d`](particles2d.md). | The `filter` and `wrap` of its textures, which replace the ones that the file names. |
| `imageShape2d` | None, so load an image with the type `'imageShape2d'` | An `ImageShape2D` from [`haylen.particles2d`](particles2d.md#imageshape2d), the visible pixels of the image for the `image` shape of emitters. | The option `source` is the `{x, y, width, height}` part of the image to read, the whole image by default. The option `alphaThreshold` is the alpha that a pixel needs to count, `0.5` by default. |
| `navMesh2d` | `.navmesh2d` | `NavMesh2D` from [`haylen.navigation2d`](navigation2d.md#navmesh2d), a navigation mesh that [`mesh:encode`](navigation2d.md#meshencode) wrote, checked and triangulated on a worker thread. | None. |
| `model3d` | `.glb`, `.gltf` | A [`Model3D`](graphics3d.md#model3d) from [`haylen.graphics3d`](graphics3d.md), a glTF file with its meshes, materials and textures on the GPU, its nodes, skeleton and clips, read and decoded on a worker thread, as the [models guide](../3d/models.md) explains. In development, a changed file changes the model and the copies of it in place, as [changing a model while the app runs](../3d/models.md#changing-a-model-while-the-app-runs) explains. | The option `keepData = true` keeps the data of its meshes on the CPU, as the option of [`graphics3d.newMesh`](graphics3d.md#graphics3dnewmeshoptions) does, and `mergeStatic = true` joins its [meshes that never move](../3d/models.md#loading-a-model). The options `barycentrics = true` and `edgeAngle` give its meshes the coordinates of a [wireframe](../3d/materials.md#wireframes), as those of [`graphics3d.newModelAsync`](graphics3d.md#graphics3dnewmodelasyncbytes-options) do. The option `proceduralSize`, 1024 by default, gives the texels along each side of one repeat of the textures that its [procedural graphs](../3d/models.md#procedural-textures-of-gltf) paint. The option `anisotropy` gives the most samples of [anisotropic filtering](graphics.md#graphicsnewtexturewidth-height-options) of its textures, from 1 to the `maxAnisotropy` of the device, which is the default. It reaches every texture that its sampler blends and that has mipmaps, and the others keep one sample. The option `stream = true` [streams the levels](../3d/models.md#streaming-a-model) of its KTX2 textures and of its meshes with levels of detail. The option `limits` is a table of the [limits of the glTF reader](gltf.md#limits), which only refuse a file, so loads that differ in them alone share the model once it is loaded. |
| `lightProfile3d` | `.ies` | A [`LightProfile3D`](lighting3d.md#lightprofile3d) from [`haylen.lighting3d`](lighting3d.md), the photometric data of an IES file of LM-63 that a point light shines by, read on a worker thread, as the [lighting guide](../3d/lighting.md#light-profiles) explains. | None. |
| `material3d` | `.material3d` | A [`Material3D`](graphics3d.md#material3d) from [`haylen.graphics3d`](graphics3d.md), a JSON file of the options of a material by their names, whose textures, images and shader load first as assets of their own, as [material files](../3d/materials.md#material-files) describe. In development, a changed file changes the material in place. | None. |
| `splats3d` | `.spz` | A [`Splats3D`](graphics3d.md#splats3d) from [`haylen.graphics3d`](graphics3d.md), the gaussian splats of a compressed file of the format SPZ, read and packed on a worker thread, as the [rendering guide](../3d/rendering.md#files-of-splats) explains. | The option `colorSpace` is the color space of its colors, `'srgb'` by default or `'linear'`. The option `axes` is where its splats lie, `'rightUpBack'` by default, with `y` up and `z` toward the viewer, or `'leftUpFront'`, the same splats after a half turn around `y`. |
| `vertexAnimation3d` | `.vertexanimation` | A [`VertexAnimation3D`](graphics3d.md#vertexanimation3d) from [`haylen.graphics3d`](graphics3d.md), the clips of a mesh as frames that the vertex stage plays for a [crowd](../3d/surfaces.md#crowds), which [`haylen app bake vertex-animation`](../reference/commands.md#app-bake-vertex-animation) wrote, read and checked on a worker thread. | None. |
| `volume3d` | None, so load it with the type `'volume3d'` | A [`VolumeData3D`](graphics3d.md#volumedata3d) from [`haylen.graphics3d`](graphics3d.md), the values of a volume from a KTX2 file of a 3D texture in the format `r8`, `r16Float` or `r32Float`, read on a worker thread, as the [volumes guide](../3d/volumes.md#the-values) explains. | None. |
| `navMesh3d` | `.navmesh3d` | `NavMesh3D` from [`haylen.navigation3d`](navigation3d.md#navmesh3d), a baked navigation mesh that [`haylen app bake navmesh`](../reference/commands.md#app-bake-navmesh) or [`mesh:encode`](navigation3d.md#meshencode) wrote, checked and assembled on a worker thread. | None. |
| `terrain3d` | `.terrain3d` | A [`Terrain3D`](terrain3d.md#terrain3d) from [`haylen.terrain3d`](terrain3d.md), a JSON file of its options that names the files of its heights, holes, paint and density maps, as [terrain files](terrain3d.md#terrain-files) describe, read on a worker thread. Every load of the file shares one terrain, while the `terrain3d` component of a node takes a copy. In development, a changed file changes the terrain and every copy that the app did not edit in place. | None. |
| `tileMap3d` | `.tilemap3d` | A [`TileMap3D`](terrain3d.md#tilemap3d) from [`haylen.terrain3d`](terrain3d.md), a JSON file of its cells that names its tileset, as [tile map files](terrain3d.md#tile-map-files) describe. Every load of the file shares one map, while the `tileMap3d` component of a node takes a copy. In development, a changed file changes the map and every copy that the app did not edit in place. | None. |
| `tileset3d` | `.tileset3d` | A [`Tileset3D`](terrain3d.md#tileset3d) from [`haylen.terrain3d`](terrain3d.md), a JSON file that makes tiles of the nodes of glTF files, as [tileset files](terrain3d.md#tileset-files) describe. In development, a changed file changes the tileset in place. | None. |
| `tiled` | `.tmj` | A `MapAsset2D`, Tiled map data for `tiled.newMap()` from [`haylen.tiled`](tiled.md). | The `filter` and `wrap` of its tileset and layer images, and the `project` file whose classes fill in default members. |
| `tiledWorld` | `.world` | A list of the maps of a Tiled world. | None. |
| `tiledRules` | None, so load a rules file or a rule map with the type `'tiledRules'` | Automapping rules for `map:automap()` from [`haylen.tiled`](tiled.md#automapping). | The `filter` and `wrap` of the tileset images of its rule maps. |

#### The cache

Assets are cached by type, path and options. Loading the same asset again returns the same object while anything still holds it, such as a Lua variable, another asset or a preload group. So two loads of one asset compare equal with `==`, whatever its type. An asset that nothing holds leaves memory. When a load asks for it again within 5 seconds of the load before, the cache keeps it until no load asked for it for 5 seconds, so a script that loads an asset in its `draw` decodes the file no more than twice. At most 32 assets stay this way, and a low memory warning lets go of them. Load what a scene draws in its `load` or `enter` and hold it in a field of the scene. Then it decodes once, off the frame where the load is asynchronous, while the first two loads in a `draw` each hold a frame up for as long as the file takes to decode. Different options load a separate asset, besides those that only refuse a file, such as the `limits` of a model.

Atlases, skeletons, particle effects and Tiled maps share their images with textures loaded directly with the same `filter` and `wrap`. Tiled images with a transparent color are the exception: they stay private to their map. A particle effect loads the images it names as textures of the cache before it is ready. So effects that share an image, such as the effects of one atlas, decode it once however many of them load at the same time.

### Loading

#### assets.load(path, type, options)

Loads an asset at once and returns it. The `type` is optional, and the file extension picks it when it is `nil`. The `options` are optional.

A synchronous load never waits for a download. So an asset that [downloads later](../content/loading.md#delivery) and is not on the device yet raises `The asset "<path>" is not on the device yet, since it downloads when the app asks for it. Load it with "loadAsync" or a preload group, which bring it first.`. The functions `assets.json`, `assets.text` and `assets.bytes` raise the same. An asset that is on the device and names a file that is not, such as a map whose tileset downloads later, raises `The asset "<path>" needs the file "<file>", which is not on the device yet, since it downloads when the app asks for it. Load the asset with "loadAsync" or a preload group, which bring its files first.`. A file whose extension no type handles raises `No asset type handles the file "<path>". Pass its type or use an extension that an asset type handles.`, and an unknown type raises `The asset type "<type>" does not exist. Load the asset with a type that the engine or a plugin of the app adds.`.

```lua
local assets = require('haylen.assets')

local hero = assets.load('images/hero.png')
local pixels = assets.load('images/tiles.png', nil, {filter = 'nearest', wrap = 'repeat'})
local level = assets.load('data/level.json')
local theme = assets.load('music/theme.ogg', 'sound', {stream = true})
local atlas = assets.load('sprites/hero.json', 'spriteAtlas2d')
print(hero.width, hero.height, #level.enemies, theme.duration, #atlas:frameNames())
```

#### assets.texture(path, options)

Loads a texture at once with the options of the type `texture`, such as `filter`, `wrap` and `mipmaps`, and returns it.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local portrait = assets.texture('images/portrait.png', {filter = 'linear'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(portrait, 40, 40)
    end,
})
```

#### assets.font(path, options)

Loads a font at once and returns it. It takes a TrueType or OpenType font, or a collection of them, with the options `bakeSize`, `spread`, `atlasSize` and `face`, or a BMFont `.fnt` file with the `filter` and `wrap` of its pages. Load a grid font with `assets.load(path, 'gridFont', options)` instead.

A file whose extension no asset type handles, such as `.woff`, raises `No asset type handles the file "<path>". Pass its type or use an extension that an asset type handles.`. A file of another asset type, such as an image, raises the `bad argument` error of Lua with `expected a .ttf, .otf, .ttc or .fnt file`. A font option that is not a number raises `The key "<option>" of the options of a font needs a number, not <value>.`, with the value as JSON. A `spread`, `atlasSize` or `face` with a fraction raises `The key "<option>" of the options of a font needs a whole number, not <value>.`, one beyond the whole numbers of 32 bits raises `The key "<option>" of the options of a font needs a whole number from -2147483648 to 2147483647, not <value>.`, and a `bakeSize` beyond the range of a float raises `The key "bakeSize" of the options of a font needs a number of the range of a float, not <value>.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local title = assets.font('fonts/title.ttf', {bakeSize = 64})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(title, 'Haylen Island', 80, 80, {size = 72})
    end,
})
```

#### assets.shader(path)

Loads a `.shader` file at once and returns its Shader, for `graphics2d.newMaterial`. On Metal the programs of the shader start compiling on worker threads as soon as the file is read. So a scene that loads its shaders with `assets.loadAsync` or a preload group in its `load` hook gives them the time of its loading, as [shader load time](../graphics/shaders.md#load-time) explains. In development, a changed `.shader` file reloads in place, so every material of the shader draws with the new programs from the next frame.

A file that is not a compiled shader of this version of the engine raises `The shader file "<path>" is damaged or was made by another version of the Haylen shader compiler. Run the app with "haylen app run", which compiles its shaders again.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local shader = assets.shader('shaders/ripple.shader')
local ripple = graphics2d.newMaterial(shader, {strength = 0.03})
print(shader.name, #shader.uniforms)
```

#### assets.vectorImage(path)

Loads an `.svg` file, or a file of a [format of a plugin](../2d/graphics.md#vector-formats-of-plugins), at once and returns its [`VectorImage`](graphics.md#vectorimage), for [`graphics2d.drawVector`](graphics2d.md#graphics2ddrawvectorimage-x-y-options). A file that no format reads raises `The image "<path>" is damaged, or it is not a file of a format of vector images that the engine or a plugin reads, which are .svg.`, and an SVG document without a size raises `The image "<path>" is not an SVG document with a size. Give its root element a view box, or a width and a height.`.

```lua
local assets = require('haylen.assets')

local icon = assets.vectorImage('icons/heart.svg')
print(icon.width, icon.height)
```

#### assets.json(path)

Reads a JSON file and returns it as plain Lua values.

```lua
local assets = require('haylen.assets')

local config = assets.json('data/balance.json')
print(config.player.speed)
```

#### assets.text(path)

Reads a file and returns its bytes as a Lua string, without caching it.

```lua
local assets = require('haylen.assets')

local credits = assets.text('data/credits.txt')
for line in credits:gmatch('[^\n]+') do
    print(line)
end
```

#### assets.bytes(path, options)

Reads a file and returns its raw bytes as a Lua string, without caching it. Lua strings hold any bytes, so the result is the same as `assets.text()`. The name tells readers that the file is binary data, such as a level format of your own.

```lua
local assets = require('haylen.assets')

local level = assets.bytes('levels/cave.bin')
local width, height = string.unpack('<I2I2', level)
print(#level, width, height)
```

The optional table `options` reads only a range of the file, and any other key raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | integer | `0` | The byte that the read starts at, counted from `0`. |
| `size` | integer | the rest of the file | The most bytes that it reads. |

It returns fewer bytes when the file ends first, and an empty string from an offset at or past the end. Only the part of the file that holds the range is read, so a file of any size, such as a large data set or a recording, reads in parts in bounded memory.

- A whole read of a file larger than one gibibyte raises `The package file "<file>" holds <size> bytes, more than a whole read allows. Read it in ranges instead.`. Read such a file in ranges.
- A range that covers more than one gibibyte of the file raises `The range of <size> bytes of the package file "<file>" is more than one read allows. Read it in smaller ranges instead.`. A larger `size` still reads the rest of a smaller file.
- A negative `offset` or `size` raises an error that names the option.

```lua
local assets = require('haylen.assets')

-- Reads a large file of records of a fixed size, one record at a time.
local recordSize = 64
local count = assets.fileSize('levels/history.bin') // recordSize
for index = 0, count - 1 do
    local record = assets.bytes('levels/history.bin', {offset = index * recordSize, size = recordSize})
    local tick, x, y = string.unpack('<I4ff', record)
    print(tick, x, y)
end
```

#### assets.decode(name, bytes, type, options)

Makes an asset from bytes that the app holds and returns it, such as a file that the app downloaded, a file that the person picked or a file of an [app group](storage.md#storagesharedgroup). A file of the storage of the app needs no bytes, since it loads by its [address](storage.md#addresses). The bytes are a string, a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) or a float buffer. Every asset type takes bytes as it takes a file, the types of plugins and of scripts too, with the same `type` and `options` as [`assets.load`](#assetsloadpath-type-options): an image, a font, a shader, a Tiled map or world, a color table, a sound, a video and any other.

The `name` stands for the path of a file. The extension of the name picks the type when `type` is `nil`, the messages name it, and the files that the asset names, such as the tilesets of a map or the pages of a bitmap font, load from the folder of the name in the package. An asset from bytes stays out of the cache and its events, so every call makes a new asset, and it is released once nothing holds it. A video from bytes plays from the bytes it holds, so a file of the package with the same path never reaches it. A failure raises the sentence of [`assets.load`](#assetsloadpath-type-options), which names the asset by its name.

```lua
local assets = require('haylen.assets')
local storage = require('haylen.storage')

-- The files that another app of the developer shares through the app group.
local shared = storage.shared('group.com.example.notes')
local avatar = assets.decode('shared/avatar.png', shared:readText('avatar.png'))
local level = assets.decode('levels/custom.tmj', shared:readText('levels/custom.tmj'))
local title = assets.decode('shared/title', shared:readText('fonts/title.otf'), 'font', {bakeSize = 48})
print(avatar.width, level.width, title:lineHeight(48))
```

### Loading in the background

#### assets.loadAsync(path, type, options)

Starts loading an asset in the background and returns a promise. The `type` and `options` work as in [`assets.load`](#assetsloadpath-type-options), and the options also take two keys of the call, which `assets.load` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The owner and the cancellation stop the load when they end first, as the [owners](events.md#owners) of `haylen.events` end what they own. Without an `owner` the load takes the default owner, so in development a load that a module starts while its top level runs is cancelled when the module reloads. An asset that is not on the device yet downloads first, as [`haylen.content`](content.md) brings it, with the files that it names, such as the tilesets of a map, and a failed download rejects the promise with its message. A file whose source answers or sends its bytes later, such as an `http` or `https` address on a page, which cannot wait for the network, is opened again in a later frame and read on from where it stopped once more bytes arrived. Reading and decoding run on worker threads. The frame thread creates the GPU resources within the [upload budget](#assetssetuploadbudgetseconds) of each frame, so the app keeps running smoothly while large files load.

While the app is in the background, a load finishes only in an app that [plays there](../audio/audio.md#loading-while-the-app-is-away). In any other app it waits, and its promise settles once the app comes back.

Promises come from the `async` module of Varn. Call `:await()` on a promise inside a task started with `async.spawn()`. The task pauses until the asset is ready and resumes in a later frame. The method `:await()` returns the asset on success. On failure it returns three values instead of raising: `nil`, the error message and the failure table `{code, message, data}`, so check the first value. The `message` of the table is the same sentence, and `data.path` is the path that the call named. The `code` tells why the load failed:

| Code | Reason |
| --- | --- |
| `notFound` | The package has no file at the path. |
| `download` | The asset, or a file that it names, did not come down to the device. The message names the file. |
| `unreadable` | The file is there, but it could not be read or decoded. |
| `creation` | The asset decoded, but its type could not build it, or it needs itself through the files that it names. |
| `typeRemoved` | The plugin that adds the type of the asset ended before the load finished. |
| `cancelled` | The owner or the cancellation of the call ended before the load finished. The message is `The call "assets.loadAsync" was cancelled.`, the table has no `data`, and this rejection never stops the app, even when nothing awaits it. |

A load whose promise nothing awaits or catches stops the app when it fails, as an [unobserved rejection](../core/lua.md#asynchronous-code) does. An unknown type or invalid options still raise at once, when `assets.loadAsync()` is called.

```lua
local async = require('async')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        async.spawn(function()
            local background, message, failure = assets.loadAsync('images/background.png'):await()
            if not background then
                log.error('The background did not load (' .. failure.code .. '): ' .. message)
                return
            end
            self.background = background
        end)
    end,
    render = function(self)
        graphics2d.beginScreen()
        if self.background then
            graphics2d.draw(self.background, 0, 0)
        end
    end,
})
```

#### assets.decodeAsync(name, bytes, type, options)

Makes an asset from bytes in the background, as [`assets.decode`](#assetsdecodename-bytes-type-options) does, and returns a promise of it. The bytes are copied once, so the app may change its own bytes at once. The options take the `owner` and the `cancel` of [`assets.loadAsync`](#assetsloadasyncpath-type-options), and the promise rejects with the same codes, whose `data.path` is the name. The message of a cancellation is `The call "assets.decodeAsync" was cancelled.`.

```lua
local async = require('async')
local assets = require('haylen.assets')
local storage = require('haylen.storage')

async.spawn(function()
    local bytes, problem = storage.readTextAsync('photos/beach.jpg'):await()
    if not bytes then
        print(problem)
        return
    end

    local photo, message = assets.decodeAsync('photos/beach.jpg', bytes, nil, {filter = 'linear'}):await()
    if not photo then
        print(message)
        return
    end
    print(photo.width, photo.height)
end)
```

Several loads can run at once. Wait for them together with `async.all()`, which returns `nil` and the first error when any of them fails.

```lua
local async = require('async')
local assets = require('haylen.assets')

async.spawn(function()
    local loaded, err = async.all({
        assets.loadAsync('images/hero.png'),
        assets.loadAsync('sfx/jump.wav'),
        assets.loadAsync('maps/island.tmj'),
    }):await()
    if loaded then
        local hero, jump, island = loaded[1], loaded[2], loaded[3]
        print(hero.width, jump.duration, island.path)
    end
end)
```

### Files

#### assets.exists(path)

Returns `true` when the file exists in the content folder.

```lua
local assets = require('haylen.assets')

if assets.exists('maps/bonus.tmj') then
    print('The bonus level is included.')
end
```

#### assets.bytesAsync(path, options)

Reads a file, or a range of it, like [`assets.bytes`](#assetsbytespath-options), but on the I/O pool, so a large read never holds a frame up. It returns a promise that resolves to the bytes as a Lua string. A file that downloads on demand in a protected release comes down first, as `assets.loadAsync` brings it, and a file whose source sends its bytes later, such as an `http` or `https` address on a page, is read on in later frames as they arrive. The promise rejects with a code of [`assets.loadAsync`](#assetsloadasyncpath-type-options): with `notFound` and the message of `assets.bytes` for a file that does not exist, with `download` and the message of `content.prefetchAsync` for a download that fails, and with `unreadable` for every other failure, with `The bytes of the asset "<path>" did not arrive in 30 seconds.` for bytes that stop arriving, and for more than one gibibyte with `The asset "<path>" holds <size> bytes, more than a whole read allows. Read it in ranges instead.` or `The range of <size> bytes of the asset "<path>" is more than one read allows. Read it in smaller ranges instead.`.

The table `options` is optional. A read that the call gave up still runs to its end on the I/O pool, its bytes never reach the app, and the promise rejects with the message `The call "assets.bytesAsync" was cancelled.`. An unknown option raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset`, `size` | integer | the whole file | The range to read, as in `assets.bytes`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local assets = require('haylen.assets')

async.spawn(function()
    local header, err = assets.bytesAsync('recordings/match.bin', {size = 64}):await()
    if not header then
        print(err)
        return
    end
    print(string.unpack('<I4', header))
end)
```

#### assets.fileSize(path)

Returns the size of a file in bytes, without reading it. A missing file raises `The package file "<file>" was not found.`.

```lua
local assets = require('haylen.assets')

print(assets.fileSize('music/theme.ogg'))
```

#### assets.list(folder)

Returns a sorted list of every file under a folder of the content folder, files in subfolders included, as paths relative to the content folder. Without a folder it lists every asset. A missing folder gives an empty list. A folder that leads out of the content folder, such as `'..'`, raises `The path "<folder>" must stay inside its root folder.`. An app that runs from a folder raises `The package folder "<folder>" could not be listed, and the file system reported "<reason>".` when a folder under it cannot be read, instead of listing part of its files.

```lua
local assets = require('haylen.assets')

for _, path in ipairs(assets.list('maps')) do
    if path:match('%.tmj$') then
        print(path)
    end
end
```

#### assets.typeForPath(path)

Returns the name of the asset type that handles the file, picked by its extension without regard to case, as `assets.load()` picks it. A file whose extension no type handles raises `No asset type handles the file "<path>". Pass its type or use an extension that an asset type handles.`.

```lua
local assets = require('haylen.assets')

for _, path in ipairs(assets.list('sfx')) do
    if assets.typeForPath(path) == 'sound' then
        print('Sound effect', path)
    end
end
```

#### assets.hasType(name)

Returns `true` when an asset type with that name is registered, such as `'texture'`, `'sound'` or a type that a C++ plugin added.

```lua
local assets = require('haylen.assets')

if assets.hasType('tiled') then
    print('Tiled maps can be loaded.')
end
```

#### assets.addExtensions(type, extensions, options)

Makes the files of more extensions load as an asset type when a load names no type, and returns a [`Connection`](signal.md#connection) that removes them. The list `extensions` holds each extension with its dot, such as `'.opus'`, and matches without regard to case. The extensions added last answer first, before the extensions of the types, until the connection is disconnected or the owner ends. The table `options` takes `owner`, and any other key raises `Unknown option "<key>".`. A type that does not exist raises `No asset type is named "<type>", so no extension can load as it.`, and an extension without its dot raises `The extension "<extension>" of the asset type "<type>" is not the end of a file name. Name it with its one dot, such as ".opus".`.

```lua
local assets = require('haylen.assets')

-- The levels of the app are JSON files named after the level.
assets.addExtensions('json', {'.level'}, {owner = self})
local forest = assets.load('levels/forest.level')
```

### Asset types of scripts

A script adds an asset type of its own for the files of a format that the app reads itself, such as the levels of a game in a text format. The asset manager reads the file on the I/O pool, the functions of the type run on the frame thread, and the assets of the type share the cache, the preload groups and the delivery of every other asset.

#### assets.addType(type, options)

Adds an asset type that the table `type` describes and returns a [`Connection`](signal.md#connection) that removes it. The type loads until the connection is disconnected or the owner ends, and its loads hand out an [`Asset`](#asset). The table `options` takes `owner`, which is the [default owner](events.md#owners) when it is left out, and any other key raises `Unknown option "<key>".`. The table `type` takes these keys, and any other key raises `Unknown option "<key>".`:

| Key | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name that loads give the type, such as `'level'`. |
| `extensions` | list of strings | The extensions with their dot, such as `'.level'`, whose files load as the type when a load names no type. When several types name one extension, the type added last loads its files. |
| `options` | list of strings | The names of the options that the loads of the type take. Equal options share one asset, and `owner` and `cancel` belong to the loads themselves, so no type takes them. |
| `load` | `load(bytes, path, options)` | Returns the value of an asset from the bytes of its file as a Lua string, its path and the table of its options. It must return a value other than `nil`. |
| `reload` | `reload(value, bytes, path, options)` | Optional. Returns the value of an asset whose file changed, which may be its value changed in place. Without it, an asset whose file changed leaves the cache, so the next load reads the file again, and its live assets announce `assetChanged`. |

A type without a name raises `An asset type of Lua needs its "name", the name that its loads give it.`, a type without `load` raises `The asset type "<name>" needs the function "load", which returns the value of an asset made from the bytes of its file.`, an extension without its dot raises the sentence of [`assets.addExtensions`](#assetsaddextensionstype-extensions-options), and a name that another type has raises `The asset type "<name>" exists already. A plugin that changes how it loads replaces it by its name.`, which `assets.replaceType` does. The name of a type of the engine or of a plugin raises `The asset type "<name>" belongs to the engine or to a plugin, so an asset type of Lua takes another name.`, even while its plugin is left out. A name never starts with `haylen.`, which marks what the engine gives. A type that a later version of the engine adds is loaded by such a name, so it never takes the name of a type of yours. A load fails with the code `creation` when `load` raises an error or returns `nil`, as `The function "load" of the asset type "<name>" returned nothing for "<path>". Return the value of the asset.`.

```lua
local assets = require('haylen.assets')

-- A level file holds one row of tiles on each line.
assets.addType({
    name = 'level',
    extensions = {'.level'},
    load = function(bytes, path, options)
        local rows = {}
        for line in bytes:gmatch('[^\n]+') do
            rows[#rows + 1] = line
        end
        return {rows = rows}
    end,
    reload = function(level, bytes)
        level.rows = {}
        for line in bytes:gmatch('[^\n]+') do
            level.rows[#level.rows + 1] = line
        end
        return level
    end,
}, {owner = self})

local forest = assets.load('levels/forest.level')
print(#forest.value.rows)
```

#### assets.replaceType(type, options)

Puts an asset type of the scripts in the place of the type of the same name, with the keys and the options of [`assets.addType`](#assetsaddtypetype-options), and returns a [`Connection`](signal.md#connection). The type it replaced loads again once the connection is disconnected or the owner ends. A type without `extensions` keeps the ones of the type it replaces. Only a type of the scripts can be replaced this way, so a name that no type has raises `No asset type is named "<name>", so there is none to replace.`, and the name of a type of the engine or of a plugin raises the error of `assets.addType`. Assets already in the cache stay as their type made them.

```lua
local assets = require('haylen.assets')

-- A mode of the editor reads levels with markers for the hidden tiles.
local editing = assets.replaceType({
    name = 'level',
    load = function(bytes)
        return {rows = {bytes}, editing = true}
    end,
}, {owner = self})

editing:disconnect()
```

#### Asset

The value that the loads of an asset type of the scripts or of a [plugin](#asset-types-of-plugins) hand out. Two loads of the same file with equal options hand out the same asset, and `==` compares them. The cache keeps the asset while a Lua value or a preload group holds it, and once nothing does it leaves memory and `assetUnloaded` is published.

| Property | Type | Meaning |
| --- | --- | --- |
| `value` | any | The value that `load` returned, or the value that `reload` returned last. For a type of a plugin, the object that the plugin made of the file, whose properties the plugin registers. Read-only. |
| `type` | string | The name of the asset type. Read-only. |
| `path` | string | The path of the file, relative to the content folder. Read-only. |

```lua
local assets = require('haylen.assets')

local level = assets.load('levels/forest.level')
print(level.type, level.path, #level.value.rows)
```

#### assets.reload(path)

Reloads every live asset that a changed file reaches, a path relative to the content folder, and returns the table `{inPlace = count, stale = count}`. The assets of types that reload change in place, so every holder sees the new content and `assetReloaded` is published. The assets of the other types leave the cache and count as stale, and `assetChanged` is published for them. Assets that nothing holds just leave the cache. An asset that still loads reads the changed file once more, so its load hands out the new content and counts as neither. The file reaches the assets read from it, the ones whose type read it beside their own file, such as a model whose image changed, and the ones that use an asset that went stale, as [hot reload of assets](#hot-reload-of-assets) describes. Development reloads every changed file this way by itself, so an app calls it for files that it changes on its own, such as a mounted folder of a mod. A file that no longer reads raises the error of its type, and the asset stays as it was.

```lua
local assets = require('haylen.assets')

local reloaded = assets.reload('levels/forest.level')
print(reloaded.inPlace, reloaded.stale)
```

#### assets.dependencies(path, type, options)

Returns what a loaded asset used as it loaded, a list of tables `{path = string, type = string}` that names each use once, or `nil` when nothing holds the asset loaded. It never loads an asset. The `type` and `options` work as in [`assets.load`](#assetsloadpath-type-options), so the call names the asset by the values that loaded it.

A use with a `type` is another asset, such as the texture of a material. A use without one is a file that the type read beside the file of the asset, such as the buffer of a `.gltf` file. The list holds the direct uses alone, so a tool that wants the whole chain asks for the uses of each asset in turn.

```lua
local assets = require('haylen.assets')

local crate = assets.load('materials/crate.material3d')
for _, use in ipairs(assets.dependencies('materials/crate.material3d') or {}) do
    print(use.path, use.type or 'file')
end
```

#### assets.normalizeOptions(type, options)

Returns the options of a load of the type in the form that the cache compares, with the defaults of the type filled in where the type has them, so two tables that load the same asset return equal options. A type that does not exist raises `The asset type "<type>" does not exist. Load the asset with a type that the engine or a plugin of the app adds.`, and an option that the type does not take raises `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')

local options = assets.normalizeOptions('texture', {filter = 'linear'})
print(options.filter, options.wrapU)
```

### Asset types of plugins

A plugin adds asset types of its own through the plugin contract, each named after the id of the plugin, a dot and a `camelCase` word, such as `maps.heightMap`, as the [loading guide](../content/loading.md#asset-types-of-plugins) explains. Its files load with `assets.load`, `assets.loadAsync` and the preload groups like the files of any other type, by their extensions or by the name of the type, and every load hands out an [`Asset`](#asset) whose `value` is the object that the plugin made of the file. Its assets reload in place when the plugin says they do, and [`assets.hasType`](#assetshastypename) tells whether the plugin is in the app.

```lua
local assets = require('haylen.assets')

local island = assets.load('maps/island.heights', 'maps.heightMap')
print(island.type, island.path, island.value.width)
```

### Packages over the app

A folder or a zip file of the disk mounts over the package of the app, such as a mod that the person installed or a level pack that a store delivered. Its files cover the files of the app with the same paths.

#### assets.addPackage(path, options)

Mounts the folder or the zip file at the absolute `path` and returns a [`Connection`](signal.md#connection) that removes it. The package holds its files at the paths of an app package, so its `content/textures/hero.png` covers the hero of the app, and its `source/levels/cave.lua` the module `levels.cave`. The package mounted last covers the ones before it, and [`assets.list`](#assetslistfolder) lists the files of every one. A mount covers what loads after it, so mount the packages before the scene that uses them, and call [`assets.reload`](#assetsreloadpath) for what is in use. The table `options` takes `owner`, whose end removes the package, and any other key raises `Unknown option "<key>".`.

The app reads nothing of the machine besides the files of the package: a path with `..` out of the folder is refused, and a link that leads out of it names no file. A mod still runs its Lua modules with the rights of the app, so mount only what the person chose to install.

```lua
local assets = require('haylen.assets')
local storage = require('haylen.storage')

local mods = {}

function mods:start()
    for _, name in ipairs({'castle', 'harbor.zip'}) do
        local mod = assets.addPackage(storage.root() .. '/mods/' .. name, {owner = self})
        print(name, mod.connected)
    end
end

return mods
```

### Sources

A source tells the assets which files are on the device and brings the others, such as the files of a catalog that a script downloads from a server of the app. The content plugin is the source of every app, as [delivery](../content/loading.md#delivery) describes, and a source added later answers in its place while it lives.

#### assets.addSource(source, options)

Adds a source and returns a [`Connection`](signal.md#connection) that removes it. The last source added that lives answers, so once it ends the source before it answers again, and without any source every file is on the device. The table `source` holds two functions:

| Key | Function | Meaning |
| --- | --- | --- |
| `isLocal` | `isLocal(path)` | Returns `true` when the file of the path is on the device and `false` when it must be brought first. It runs on every load, so keep it as cheap as a table lookup. |
| `acquire` | `acquire(paths, progress, done)` | Brings the files of the list `paths`, calls `progress(share)` with the share brought from `0` to `1` as often as it likes, and then `done()` once they are on the device, or `done(reason)` with the sentence that says why they are not. |

A synchronous load of a file that `isLocal` holds off the device fails, and `assets.loadAsync`, `assets.preloadAsync` and the files that a loader reads call `acquire` first. What `progress` and `done` report reaches the loads in a later turn of the frame, even when `acquire` calls them at once. A load fails with the reason of `done`, with the error of an `acquire` that raises one, and when the script lets go of `done` without calling it. The table `options` takes `owner`, whose end removes the source, and any other key raises `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local async = require('async')
-- The module of the app that downloads the files of its catalog and returns a promise.
local catalog = require('catalog')

local plugin = {}
local downloaded = {}

function plugin:start()
    assets.addSource({
        isLocal = function(path)
            return not path:find('^catalog/') or downloaded[path] == true
        end,
        acquire = function(paths, progress, done)
            async.spawn(function()
                local _, failure = catalog.download(paths, progress):await()
                if failure then
                    done('The catalog could not download: ' .. tostring(failure))
                    return
                end

                for _, path in ipairs(paths) do
                    downloaded[path] = true
                end
                done()
            end)
        end,
    }, {owner = self})
end

return plugin
```

#### assets.acquireAsync(paths, options)

Brings the files of the list `paths` that are not on the device through the source, without loading them, such as the files that a loader of a plugin reads beside an asset. It returns a promise that resolves with `true` once every file is on the device, at once when they all are, and rejects with the code `download` and the reason of the source when a file did not come down. The table `options` takes the keys of the call, and any other key raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local assets = require('haylen.assets')

async.spawn(function()
    local brought, message = assets.acquireAsync({'music/theme.ogg', 'music/boss.ogg'}):await()
    if not brought then
        print(message)
    end
end)
```

#### assets.requireLocal(path)

Raises `The asset "<path>" is not on the device yet, since it downloads when the app asks for it. Load it with "loadAsync" or a preload group, which bring it first.` when the file of the path is not on the device, the error that a synchronous load raises for it, and does nothing otherwise. Use it before reading a file of the content folder with code of its own.

```lua
local assets = require('haylen.assets')

local ok, message = pcall(assets.requireLocal, 'levels/forest.level')
if not ok then
    print(message)
end
```

### Preload groups

A preload group names a set of assets that load together in the background and are released together. Groups suit loading screens and levels: preload the group of the next level, show progress while it loads, and unload the group of the previous level. The [loading guide](../content/loading.md#preload-groups) shows groups at work with scenes.

A group manifest is a table or a JSON file with a `groups` object. Each group is a list of entries. An entry is either a path, or a table with `path` and optional `type` and `options`. A path that ends with `/` includes every file under that folder, in subfolders too, whose extension an asset type handles, and the `type` and `options` of that entry apply to each of those files. A JSON file that `content.groups` of `haylen.json` names also decides delivery: a rule of `content.delivery` with `group` instead of `match` makes the files of a group download in the background or on demand, as the [delivery settings](../content/content.md#delivery) describe.

```json
{
  "groups": {
    "menu": ["ui/", "fonts/title.ttf", "music/menu.ogg"],
    "island": [
      "maps/island.tmj",
      "images/units/",
      {"path": "sprites/hero.json", "type": "spriteAtlas2d"},
      {"path": "music/island.ogg", "options": {"stream": true}}
    ]
  }
}
```

#### assets.defineGroups(manifest)

Defines every group of a manifest, given as a table or as the path of a JSON file in the content folder. A group that already exists gets the new entries, as [`assets.defineGroup`](#assetsdefinegroupname-entries) describes. An empty table counts as an empty list. A manifest that breaks the format raises one sentence that names the file, or the table of `assets.defineGroups`, with the key that is wrong and what it needs:

- A manifest without a `groups` table raises `The table of "assets.defineGroups" lacks the key "groups".`, or `The file "<path>" lacks the key "groups".` for a file.
- A key that the manifest or an entry does not take raises `The key "groups.level[0]" of the table of "assets.defineGroups" has the unknown key "kind". It takes "path", "type" or "options".`.
- A group that is not a list, an entry that is neither a path nor a table, and a `path` or `type` that is not a text raise `The key "groups.level" of the table of "assets.defineGroups" needs a list, not "images/".`, with the value that was given.
- An entry table without `path` raises `The table of "assets.defineGroups" lacks the key "groups.level[0].path".`.

```lua
local assets = require('haylen.assets')

assets.defineGroups('preload.json')
assets.defineGroups({groups = {
    credits = {'images/credits/', 'music/credits.ogg'},
}})
```

#### assets.defineGroup(name, entries)

Defines one group from a list of entries in the manifest format. A list that breaks the format raises the sentences of `assets.defineGroups` for the table of `assets.defineGroup`, such as `The table of "assets.defineGroup" lacks the key "[0].path".`.

Defining a group again with the same entries changes nothing, so a scene defines its groups each time it loads. Other entries change the group:

- A loaded group counts as not loaded. It keeps what it holds until the next preload loaded the new entries, so an asset that both lists name never loads twice.
- A group that loads goes on with the new entries, and the preloads that wait for it resolve once those loaded. It checks the new entries at once, with the errors of [`assets.preloadAsync`](#assetspreloadasyncname-options).

```lua
local assets = require('haylen.assets')

assets.defineGroup('forest', {
    'maps/forest.tmj',
    'sfx/',
    {path = 'sprites/wolf.json', type = 'spriteAtlas2d', options = {filter = 'nearest'}},
    {path = 'music/forest.ogg', options = {stream = true}},
})
```

#### assets.preloadAsync(name, options)

Starts loading every asset of a group and returns a promise. The assets of the group that are not on the device yet download first, in one request that takes the first half of the progress. So a scene that preloads its groups in its `load` hook brings its content down without code of its own.

The promise resolves once every asset finished, with a list of the assets that failed, each a table with the `path` and the `type` of the asset, the `code` of its failure, one of [`assets.loadAsync`](#assetsloadasyncpath-type-options), and the `message` that says why. An empty list means that everything loaded, and the promise rejects only when its owner or its cancellation gives the call up first. Preloading a group whose assets all loaded loads nothing again, reports progress `1` and resolves with an empty list. Preloading a group whose assets failed in part loads those again, so a button that tries again only calls the function once more. When the group unloads while it loads, its promises resolve on a later frame with one failure of the code `cancelled`, without a `path` and a `type`, whose message is `The asset group "<name>" was unloaded before it finished loading.`.

The option `onProgress` receives the fraction of the group that finished, from above `0` to `1`, as the download moves on and after each asset. When some assets of the group download first, the download takes the first half of the fraction and the finished assets the second half. Otherwise the fraction is the share of finished assets. An error raised by it shows the engine error screen. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `onProgress` | `function(fraction)` | none | Hears how much of the group finished. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The owner, a table or a userdata such as a scene, also ends the progress function when it is released or collected, like the [owners of `haylen.events`](events.md#owners), and the progress function never keeps its owner alive. The cancellation ends the progress function too. Without an `owner`, the call and the progress function take the default owner, which in development is the module that preloads at its top level. A call that its owner or its cancellation gives up rejects with the message `The call "assets.preloadAsync" was cancelled.`, while the group goes on loading for the other preloads that wait for it.

The group checks every entry before it starts to load. So an error leaves the group as it was, without the progress function of that call.

- Unknown keys of `options` raise `Unknown option "<key>".`, and an owner that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`.
- An `onProgress` that is not a function raises `The option "onProgress" must be a function, not <type>.`.
- An unknown group raises `The asset group "<name>" is not defined.`.
- An entry without a type whose extension no type handles raises `No asset type handles the file "<path>". Pass its type or use an extension that an asset type handles.`, and an entry with invalid options raises the error of its options.

The group holds its assets until `assets.unloadGroup()`. So they stay cached even when nothing else refers to them, and later `assets.load()` calls return them at once.

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

local loading = {
    enter = function(self)
        self.fraction = 0
        assets.defineGroups('preload.json')
        haylen.spawn(function()
            local failures = assets.preloadAsync('island', {owner = self, onProgress = function(fraction)
                self.fraction = fraction
            end}):await()
            for _, failure in ipairs(failures) do
                log.warning(failure.path .. ': ' .. failure.message)
            end
            scene.replace(require('scenes.island'), {duration = 0.5})
        end, {owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 500, 600 * self.fraction, 20}, '#FFFFFFFF')
    end,
}

scene.push(loading)
```

#### assets.unloadGroup(name)

Releases the hold of a group on its assets. Assets that nothing else refers to leave memory, and assets still in use stay loaded. A group that is still loading stops, and the promises of its preloads resolve on a later frame with the one error `The asset group "<name>" was unloaded before it finished loading.`. The group stays defined and can be preloaded again. An unknown group raises `The asset group "<name>" is not defined.`.

```lua
local assets = require('haylen.assets')
local scene = require('haylen.scene')

scene.push({
    exit = function(self)
        assets.unloadGroup('island')
    end,
})
```

#### assets.groupProgress(name)

Returns the fraction of the group that finished loading, from `0` to `1`, the same fraction that the `onProgress` of [`assets.preloadAsync`](#assetspreloadasyncname-options) receives. A loaded group returns `1`, and a group that is not loading returns `0`. An unknown group raises `The asset group "<name>" is not defined.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

assets.defineGroups('preload.json')
assets.preloadAsync('menu')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, string.format('%d%%', assets.groupProgress('menu') * 100), 40, 40)
    end,
})
```

#### assets.groupLoaded(name)

Returns `true` when the group finished loading. An unknown group returns `false`.

```lua
local assets = require('haylen.assets')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if assets.groupLoaded('menu') then
            scene.replace(require('scenes.menu'))
        end
    end,
})
```

#### assets.groups()

Returns a sorted list of the names of every defined group.

```lua
local assets = require('haylen.assets')

for _, name in ipairs(assets.groups()) do
    print(name, assets.groupLoaded(name))
end
```

#### assets.groupPaths(name)

Returns the paths of the assets of a group in the order of its definition, with every folder of the group expanded to the files under it. An unknown group raises `The asset group "<name>" is not defined.`.

```lua
local assets = require('haylen.assets')

for _, path in ipairs(assets.groupPaths('level')) do
    print(path, assets.exists(path))
end
```

### Memory

#### assets.releaseUnused()

Lets go of the assets that only the cache keeps because they [came back](#the-cache), removes the cache entries of assets that nothing holds anymore and returns how many it removed. The memory of the other assets was already freed when their last holder let go. The engine also calls it when the platform reports low memory.

```lua
local assets = require('haylen.assets')

collectgarbage()
print(assets.releaseUnused())
```

#### assets.cachedCount()

Returns how many cached assets are still alive, which is how many distinct assets something holds.

```lua
local assets = require('haylen.assets')

print('Assets in memory', assets.cachedCount())
```

#### assets.loaded(path, type, options)

Returns whether something keeps the asset loaded that [`assets.load`](#assetsloadpath-type-options) hands out for the same `path`, `type` and `options`, so that load answers at once without reading its file. It never loads the asset, and it raises the errors of `assets.load` for a type or options that cannot load. An [image view](ui.md#uiimageviewproperties) reads the colors of pixels from the CPU while its picture is loaded as an `image`.

```lua
local assets = require('haylen.assets')

local photo = assets.load('art/photo.png', 'image')
print(assets.loaded('art/photo.png', 'image'))
```

#### assets.pendingCount()

Returns how many assets load in the background. Each asset counts once, however many `assets.loadAsync()` calls or preload groups wait for it.

```lua
local assets = require('haylen.assets')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.busy = assets.pendingCount() > 0
    end,
})
```

#### assets.setUploadBudget(seconds)

Sets how much time of each frame the asset manager spends creating the GPU resources of assets that finished decoding in the background, such as uploading textures or building font atlases. The budget is 4 milliseconds by default. Once it runs out, the rest waits for the next frame, and every frame finishes at least one asset or makes one part of an asset whose type uploads its parts one at a time, such as a texture or a mesh of a [model](../3d/models.md#loading-a-model), which goes on from its next part in the next frame. So a burst of loads spreads over frames instead of stalling one, and a transition that reveals a scene right after its load stays smooth. A budget of `0` finishes exactly one asset, or makes one part of one, per frame, and a budget below `0` or one that is not a number raises `The upload budget must be a number of seconds from 0.`, while `math.huge` finishes every decoded asset in one frame. An app in the background creates no GPU resources, so its decoded assets wait until it comes back.

```lua
local assets = require('haylen.assets')

-- A game that loads behind a covered screen can afford more of each frame.
assets.setUploadBudget(0.008)
print(assets.uploadBudget())
```

#### assets.uploadBudget()

Returns the upload budget of a frame in seconds.

```lua
local assets = require('haylen.assets')

print(string.format('%.1f ms per frame', assets.uploadBudget() * 1000))
```

#### assets.uploadCount()

Returns how many decoded assets wait for the frame thread to create their GPU resources.

```lua
local assets = require('haylen.assets')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.uploading = assets.uploadCount() > 0
    end,
})
```

### Hot reload of assets

While an app runs in development, a changed file reloads the assets that it reaches: the ones read from it, and the ones whose type read it beside their own file, such as a model whose buffer or image changed. An asset that uses another one, such as a material with its textures, shows a texture that changed in place without a reload of its own. When the asset it uses goes stale instead, the asset that uses it reloads too, up the whole chain. The function [`assets.dependencies`](#assetsdependenciespath-type-options) lists what an asset uses.

The files of one save reload together, and each asset reloads once. An asset that several of them reach, such as a model whose file, buffer and image an exporter wrote at once, counts for the first of these files in the list of the save and for that one alone. A file that does not read leaves the asset as it was, and the error names the file and the asset that uses it.

- Textures, shaders, JSON, state graphs, TrueType and OpenType fonts, sounds and the models, materials, terrains, tilesets and tile maps of 3D update in place. So every sprite that uses a texture shows the new pixels, `assets.json` returns the new data even while a preload group holds it, text drawn with a font lays out again with the glyphs of the new file, the UI draws a family of the font library that holds the font with it from the next frame, a sound plays the new samples from its next voice on, while the voices that play keep the samples they started with, every player of a state graph follows the new graph, a model of 3D changes with the copies of it, a terrain and a tile map of 3D change with the copies that the app did not edit, and a material of 3D shows the options and values of its new file on every surface that draws it. Each updated asset publishes `assetReloaded`.
- The other types leave the cache, so the next load reads the new file. A live asset of such a type, such as a sprite atlas, a particle effect, a Tiled map or a vector image, publishes `assetChanged` with its type and path, so the app loads it again where it uses it.

The [Lua guide](../core/lua.md#hot-reload) describes the rest of hot reload.

```lua
local assets = require('haylen.assets')
local events = require('haylen.events')

local level = {map = assets.json('levels/forest.json')}

-- A level that an editor changes while the app runs reads it again.
events.on('assetReloaded', function(event)
    if event.path == 'levels/forest.json' then
        level.map = assets.json(event.path)
    end
end, {owner = level})
```

### Asset types of other modules

#### Sounds

Sound files load as `haylen.Sound` for [`haylen.audio`](audio.md). Streaming suits music and long ambience, and decoding suits short effects that play often. A streamed sound never reads its file whole. Loading it reads only the header, and each voice reads the file in ranges while it plays and keeps only a bounded window of encoded bytes, which a protected release decrypts chunk by chunk. So a track of any length plays in bounded memory.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local coin = assets.load('sfx/coin.wav')
local music = assets.load('music/island.ogg', 'sound', {stream = true})
audio.play(coin)
audio.playMusic(music)
```

#### Sprite atlases

Sprite atlases are JSON files in the hash or array layout, with frame tags and slices. They have no extension of their own, so pass the type `'spriteAtlas2d'`. The image path stored in the file is relative to the JSON file, and its frame tags become animations. [`haylen.animation2d`](animation2d.md) describes the atlas.

```lua
local assets = require('haylen.assets')

local hero = assets.load('sprites/hero.json', 'spriteAtlas2d', {filter = 'nearest'})
print(hero.texture.width, #hero:animationNames())
```

#### Bitmap fonts

BMFont files load with `assets.font` or `assets.load`, in their text or binary format, and name their page images relative to the file. Images of equal cells load with the type `'gridFont'`. Both are fonts from [`haylen.text`](text.md#font) that draw text anywhere a TrueType font does.

```lua
local assets = require('haylen.assets')

local pixel = assets.font('fonts/pixel.fnt', {filter = 'nearest'})
local digits = assets.load('fonts/digits.png', 'gridFont', {characters = '0123456789', cellWidth = 12, cellHeight = 16, filter = 'nearest'})
print(pixel.nativeSize, digits:hasGlyph('7'))
```

#### Particle effects

A `.particles2d` file describes a particle effect, or a composite of several, and names its textures and the effect files it uses relative to the file. Pass the effect to `particles2d.newEmitter()` or `particles2d.newSystem()` from [`haylen.particles2d`](particles2d.md). The type `imageShape2d` reads the visible pixels of an image for emitters that spawn in the shape of a sprite.

```lua
local assets = require('haylen.assets')
local particles2d = require('haylen.particles2d')
local scene = require('haylen.scene')

local sparks = particles2d.newEmitter(assets.load('effects/sparks.particles2d'))

scene.push({
    update = function(self, dt)
        sparks:update(dt)
    end,
})
```

#### Tiled maps

A `.tmj` file is a Tiled map in the JSON format. Its tilesets and images load with it. The asset is map data with a `path` property, and `tiled.newMap()` from [`haylen.tiled`](tiled.md) turns it into a map to query and edit, which `graphics2d.newTileMapRenderer()` from [`haylen.graphics2d`](graphics2d.md#tilemaprenderer2d) draws.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/island.tmj')))

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    render = function(self)
        graphics2d.beginWorld(self.camera)
        renderer:draw(self.camera)
    end,
})
```

#### Tiled worlds

A `.world` file is a Tiled world. It loads as a list of tables with the fields `path`, `x`, `y`, `width` and `height`, one for each map of the world, with the map path relative to the content folder.

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local maps = {}
for _, entry in ipairs(assets.load('maps/world/overworld.world')) do
    maps[#maps + 1] = {map = tiled.newMap(assets.load(entry.path)), x = entry.x, y = entry.y}
end
```

## Events

The asset manager publishes these events on [`haylen.events`](events.md#engine-events), queued for the end of the frame. Each one carries a table with the `type` and the `path` of the asset.

| Event | When |
| --- | --- |
| `assetLoaded` | An asset entered the cache. |
| `assetUnloaded` | The last holder of a cached asset let it go, such as the last preload group that held it. |
| `assetReloaded` | A changed file updated a live asset in place during hot reload. |
| `assetChanged` | A changed file left a live asset of a type that cannot update in place behind during hot reload, so the app loads the file again. |

```lua
local events = require('haylen.events')

events.on('assetUnloaded', function(asset)
    print('Released ' .. asset.type .. ' ' .. asset.path)
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `The package file "<file>" was not found.` | The file does not exist in the package. |
| `The package file "<file>" holds <size> bytes, more than a whole read allows. Read it in ranges instead.` | A whole read asks for a file larger than one gibibyte. |
| `The range of <count> bytes of the package file "<file>" is more than one read allows. Read it in smaller ranges instead.` | A range read covers more than one gibibyte of a file. |
| `The package folder "<folder>" could not be listed, and the file system reported "<reason>".` | A folder of an app that runs from a folder cannot be read. |
| `The asset "<file>" needs itself through the files that it names, so none of them can load. Take the file that leads back to it out of one of them.` | A file names another file that leads back to it, such as two prefabs that hold each other. |
| `No asset of the app has the id "<id>". Give the asset that id in a file "<asset>.id" beside it, and run the app with "haylen app run".` | A reference `id:<id>` names an id that no asset has. |
| `The path "<path>" must be relative.` | A path starts with a slash or a drive letter. |
| `The path "<path>" must stay inside its root folder.` | A path uses `..` to leave the content folder. |
| `An asset path cannot be empty.` | The path is empty. |
| `The asset path "<path>" names no plugin after "@", such as "@ocean-kit/models/buoy.glb".` | A path starts with `@` without the id of a plugin. |
| `The asset path "<path>" names the plugin "<id>" and no file of its content, such as "@<id>/models/buoy.glb".` | A path names a plugin and no file in the content of the plugin. |
| `The asset "<path>" is in the content of the plugin "<id>", which the app does not list. Add the plugin to "plugins" of "haylen.json".` | A path names the content of a plugin that the package does not carry. |
| `The asset "<path>" is not on the device yet, since it downloads when the app asks for it. Load it with "loadAsync" or a preload group, which bring it first.` | A synchronous load names an asset that downloads later and has not arrived. |
| `The asset "<path>" needs the file "<file>", which is not on the device yet, since it downloads when the app asks for it. Load the asset with "loadAsync" or a preload group, which bring its files first.` | A synchronous load names an asset whose own file is on the device and that names a file which is not. |
| `The asset "<path>" comes from a source whose bytes this platform cannot wait for. Load it with "loadAsync" or a preload group, which go on once its bytes arrived.` | A synchronous load names a file whose source cannot be waited for, such as an `http` or `https` address on a page. |
| `The bytes of the asset "<path>" did not arrive in 30 seconds.` | The promise of `assets.loadAsync`, `assets.bytesAsync` or a preload group rejects with it when the bytes of such a file stop arriving. |
| `The asset "<path>" holds <size> bytes, more than a whole read allows. Load it as a stream or read it in ranges instead.` | An asynchronous load reads a file larger than one gibibyte whole. |
| `The asset "<path>" holds <size> bytes, more than a whole read allows. Read it in ranges instead.` | The function `assets.bytesAsync` reads a file larger than one gibibyte whole. |
| `The range of <size> bytes of the asset "<path>" is more than one read allows. Read it in smaller ranges instead.` | The function `assets.bytesAsync` reads a range of more than one gibibyte of a file. |
| `The file of the asset "<path>" ended before its size, so it changed while the app read it.` | An asynchronous load or read finds fewer bytes than the size of its file. |
| `No asset type handles the file "<path>". Pass its type or use an extension that an asset type handles.` | The extension belongs to no asset type, and no type was given. |
| `The asset type "<type>" does not exist. Load the asset with a type that the engine or a plugin of the app adds.` | The type argument names no asset type. |
| `The asset "<path>" did not load. The device has no memory left for this work. Load less at once, use smaller files or let go of what the app no longer needs.` | The decode of the file found no memory. |
| `The asset "<path>" needs the converter of "<extension>" files into the asset type "<type>", which left with its plugin. Keep the plugin that adds the converter while the app loads these files.` | A load takes a file whose [converter](../content/loading.md#files-of-other-formats) a plugin removed. |
| `No asset type is named "<type>", so no extension can load as it.` | The function `assets.addExtensions` names no asset type. |
| `The extension "<extension>" of the asset type "<type>" is not the end of a file name. Name it with its one dot, such as ".opus".` | An extension of `assets.addExtensions` or of an asset type has no dot at its start or more than one dot. |
| `Unknown option "<key>".` | An options table has a key that the asset type does not accept. |
| `The texture option "<option>" must be "nearest", "linear" or "pixelArt", not <filter>.` | The option `filter`, `minFilter` or `mipFilter` is not `nearest`, `linear` or `pixelArt`. The message shows it as JSON, such as `"blurry"` or `3`. |
| `The texture option "<option>" must be "clamp", "repeat", "mirror" or "border", not <wrap>.` | The `wrap`, `wrapU`, `wrapV` or `wrapW` option is not `clamp`, `repeat`, `mirror` or `border`. The message shows it as JSON. |
| `The texture option "mipmaps" must be true or false, not <value>.` | The `mipmaps` option is not a boolean. The message shows it as JSON. |
| `The texture option "anisotropy" must be a whole number, not <value>.` | The `anisotropy` option is not a whole number. The message shows it as JSON. |
| `The texture option "<option>" must be a number, not <value>.` | The `lodBias`, `minLod` or `maxLod` option is not a number. The message shows it as JSON. |
| `A texture that streams its levels takes neither "minLod" nor "maxLod", since the levels that it holds change as it draws. Load it without "stream", or leave the two options out.` | A texture loads with `stream` and with `minLod` or `maxLod`. |
| `The texture option "borderColor" must be "transparentBlack", "opaqueBlack" or "opaqueWhite", not <value>.` | The `borderColor` option names no border color. The message shows it as JSON. |
| `The texture option "colorSpace" must be "srgb", "displayP3" or "linear", not <value>.` | The `colorSpace` option names no color space of textures. The message shows it as JSON. |
| `The key "<option>" of the options of a font needs a number, not <value>.` | The `bakeSize`, `spread`, `atlasSize` or `face` of a font is not a number. |
| `The key "<option>" of the options of a font needs a whole number, not <value>.` | The `spread`, `atlasSize` or `face` of a font has a fraction. |
| `The key "<option>" of the options of a font needs a whole number from -2147483648 to 2147483647, not <value>.` | The `spread`, `atlasSize` or `face` of a font is beyond the whole numbers of 32 bits. |
| `The key "bakeSize" of the options of a font needs a number of the range of a float, not <value>.` | The `bakeSize` of a font is beyond the range of a float. |
| `The font "<path>" is damaged, or it is not a file of a font format that the engine or a plugin reads, which are <extensions>.` | No font format reads the file of a font. |
| `Font data is not a valid TrueType or OpenType font.` | A `.ttf` or `.otf` file has no glyphs, no character map, no outlines or no ascender above its descender, as the [text guide](../graphics/text.md#fonts-from-any-package) explains. |
| `The face of a TrueType font is an index from 0.` | The `face` of a font is negative. |
| `The font data holds <count> faces, so it has no face <face>.` | The `face` of a font is past the faces of its collection. |
| `The path "<path>" of a mounted package is not absolute. Name the whole path of its folder or of its zip file.` | The path of `assets.addPackage` is relative. |
| `No package is at "<path>". Mount a folder or a zip file with the files of a package, such as "content/textures/hero.png".` | Nothing lies at the path of `assets.addPackage`. |
| `The package archive "<name>" is damaged or is not a zip file. Make it again, such as with "haylen app zip".` | The file of `assets.addPackage` is no zip file. |
| `The package file "<file>" is a link that leads out of the folder of its package, which the app does not follow. Put the file itself into the folder.` | A folder of `assets.addPackage` holds a link to a file outside it, and the app read it. |
| `An asset source needs the function "isLocal", which tells whether the file of an asset is on the device.` | The table of `assets.addSource` has no function `isLocal`. |
| `An asset source needs the function "acquire", which brings the files of the assets that are not on the device.` | The table of `assets.addSource` has no function `acquire`. |
| `The function "isLocal" of an asset source must return true or false.` | The function `isLocal` of a source returned another value, which fails the load that asked. |
| `The function "done" of an asset source answers its request once.` | A script called `done` of one request a second time. |
| `The asset source let go of its request without calling "done", so the assets it was asked for did not arrive.` | A script dropped the `done` of a request without calling it, which fails the loads that wait for it. |
| `The upload budget must be a number of seconds from 0.` | The budget of `assets.setUploadBudget` is below `0` or not a number. |
| `The asset group "<name>" is not defined.` | A group function names a group that was never defined. |
| `The asset group "<name>" was unloaded before it finished loading.` | The one error that a preload resolves with when its group unloads while it loads. |
| `The "reload" of the asset type "<name>" must be a function, which returns the value of an asset whose file changed.` | The `reload` of [`assets.addType`](#assetsaddtypetype-options) is not a function. |
| `The "<key>" of the asset type "<name>" must be a list of names.` | The `extensions` or the `options` of `assets.addType` are not a list. |
| `The owner of the asset type "<name>" ended before its function "<function>" made "<file>".` | An asset of a type of a script was still loading when the owner of the type ended. |

Decoding errors, such as an image that is not a valid PNG, raise from `assets.load()` and come back as the second value of `:await()` for `assets.loadAsync()`.
