# 💡 3D lightmaps

This guide explains lightmaps, the images that hold the light of a place that stands still: what a bake computes, how to bake the scene of a glTF file from the command line and a mesh while the app runs, which things take a lightmap, how a tile map and the meshes of your code take one, what stays real time, how one material lights many copies, how the same bake lights what moves and what lightmaps cost. The [materials guide](materials.md#relief-details-and-baked-light) lists the options of a material that read them, and the [light probes](light-probes.md) light what moves.

## Why a lightmap

A lamp lights a red wall, the wall throws a part of the light onto the floor, and the floor throws some of it on. To follow that light in every frame costs much, and in a room whose lamps and walls never move the answer is the same in every frame. A lightmap holds that answer. A bake follows the light once, mostly on the machine of the developer, and writes how much light reaches each spot of each surface into an image. The app then reads one image, whatever the count of the lamps and of the bounces.

Light in an app comes in three kinds:

| Kind | Who computes it | What it lights | What may change while the app runs |
| --- | --- | --- | --- |
| Baked | The command `haylen app bake lightmaps`, before the build, or `graphics3d.bakeLightmapAsync` on the device | The surfaces that stand still, with soft shadows, the sky and every bounce | Nothing. The lamp, the surfaces and their colors stay as they were in the bake. |
| Mixed | Both: the renderer lights the surfaces, and the command bakes the bounces and the shadows of what stands still | Every surface, with highlights and with soft shadows at any distance | What moves, and the shadows that it throws. The lamp stays as it was in the bake. |
| Real time | The renderer, in every frame | Every surface, with the shadows of its lights but without bounces | Everything. |

A scene mixes both. Bake the lamps of a hall and the sun of a level whose hour never changes, make the sun of a level full of walkers mixed, and keep the torch that a player carries in real time.

## Baking a scene

The command `haylen app bake lightmaps` bakes the scene that a glTF file of the content of the app shows:

```sh
haylen app bake lightmaps samples/my-game --model models/house.glb --sky skies/noon.hdr
```

It writes `models/house-lit.glb` beside the model, which the app loads like any other model. The source stays as it is, so change the model and bake again whenever the scene changes. The [command reference](../reference/commands.md#app-bake-lightmaps) lists every option.

```lua
local assets = require('haylen.assets')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local house = assets.load('models/house-lit.glb'):instantiate(tree)
```

The bake takes this light:

- The directional, point, spot and profile lights of the file that stand still, in the units of light of the file.
- The surfaces that glow, by their `emissiveFactor`, their texture and their strength.
- The sky: the panorama of `--sky`, such as a `.hdr` or an `.exr` file, the plain color of `--sky-color`, or without both the image-based light of the file, if it has one.
- What bounces between the surfaces, up to the surfaces of `--bounces`, in the colors of their textures.

The lights that the lightmaps hold leave their nodes in the written file, so nothing lights twice. The extension `HAYLEN_lightmap` of the file names them under `lights`, for tools that want to know what was baked.

Follow these rules for a good bake:

- Give the walls a thickness, or close the rooms from outside. Light of the sky comes in through every gap, as it does in a real house.
- Start with `--density 8 --samples 64` while you place the lamps, and bake the final file with the default options.
- Raise `--samples` where the light looks spotted, such as in a room that light enters through a small window. The bake smooths the rest of the noise and never smooths across the edge of a surface or a crease.
- Raise `--density` where a sharp baked shadow matters. The light blends across the texel that holds the edge, so more texels in each meter make the edge finer. Raise `--light-radius` for softer shadows.

The same file bakes into the same bytes on every machine and with any count of `--threads`, so a baked file in the repository changes only when the scene does.

## What takes a lightmap

A mesh takes a lightmap when it stands still, a material of it is lit and it has normals. The command names each node whose mesh takes none, with the reason. These stay out:

- What moves in the file: the nodes that an animation moves, bends or hides, the bones and the bodies that physics simulates, each with everything under it.
- What the app moves. The bake cannot see the code of the app or the [behavior graphs](behaviors.md) of a file, so name those nodes with `--moving`, such as `--moving "Front door"`. The option repeats.
- Meshes whose material has a surface shader of its own or is an [impostor](surfaces.md#impostors), which read no lightmap.

What stays out throws no baked shadow and no baked light either, since it will stand elsewhere later. It takes the light of the world while the app runs: the lights that stayed, the ambient light and the [light probes](#light-for-what-moves) around it.

A light whose intensity, color or place an animation changes stays in real time by itself. Name a light that the app switches with `--real-time`, such as `--real-time Lamp`.

A mesh needs a second set of texture coordinates in which no two triangles share a place. The bake keeps the set of the file when it is good: every triangle lies inside the image, none lies over another, and the parts of the mesh keep at least three texels between them at the density of the bake, so no light runs from one part into another. It makes a set for every other mesh. A material that reads the second set for its own textures keeps the set of the file. The command then leaves out a mesh whose triangles overlap in it, and names one whose parts lie too close. A surface that shows both sides takes the light of its front on both.

## Tile maps and meshes from code

A bake reads a glTF file, so a level that your code builds goes into one first. This holds for a [tile map](tile-maps.md) and for every mesh that you make with [`graphics3d.newMesh`](meshes.md). The function [`graphics3d.writeModelAsync`](models.md#writing-nodes-into-a-glb-file) writes the nodes with their meshes, materials and lights. Run it once on your machine, as a step of making the level:

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local Hall = {}

function Hall.write(owner, map)
    async.spawn(function()
        local hall = nodes3d.tree(scene.world(owner)):add({name = 'Hall'})
        for index, piece in ipairs(map:bakeAsync({pieceCells = 16, owner = owner}):await()) do
            local node = hall:add({name = 'Piece ' .. index})
            graphics3d.setMesh(node:addComponent('mesh3d'), graphics3d.newMesh(piece.mesh, {keepData = true}), piece.materials)
        end

        hall:add({name = 'Lamp', position = m.vec3(4, 2.5, 4)}):addComponent('light3d', {type = 'point', intensity = 40, range = 12})
        graphics3d.writeModelAsync(hall, 'exports/hall.glb', {owner = owner}):await()
        print('Wrote ' .. storage.root() .. '/exports/hall.glb')
    end)
end

return Hall
```

A mesh of your own takes a node under `hall` in the same way. Keep its data on the CPU, since the export reads it there:

```lua
local pillar = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.3, bottomRadius = 0.3, height = 3}), {keepData = true})
local node = hall:add({name = 'Pillar', position = m.vec3(2, 1.5, 2)})
graphics3d.setMesh(node:addComponent('mesh3d'), pillar, {graphics3d.newMaterial({baseColor = '#D8C8A8'})})
```

Copy the file into the content of the app, such as `models/hall.glb`, and bake it like any other model:

```sh
haylen app bake lightmaps samples/my-game --model models/hall.glb
```

The game then shows the baked file where the map stood. The map stays for its colliders and for the questions of your code, and draws nothing:

```lua
level:set('visible', false)
local hall = assets.load('models/hall-lit.glb'):instantiate(tree)
```

Four things to know:

- Leave the option `lightmap` of `map:bake` out. The bake makes the coordinates itself, with the room between the parts that its own density needs.
- Every piece takes one part of a page. When the command says that a mesh does not fit, make the pieces smaller with `pieceCells`, or raise `--size`.
- The export writes no tile map by itself, only meshes, so the pieces are what it takes.
- A level that changes while the app runs, or that the app makes anew for each player, has no file to bake. Light it with [light probes](light-probes.md), or [bake it while the app runs](#baking-while-the-app-runs).

## Mixed lights

A baked lamp has no highlight on a wet floor, and a walker throws no shadow in it. A real-time sun has both, but its shadow maps end at the [shadow distance](lighting.md#lights-that-cast-shadows). A mixed light joins the two:

```sh
haylen app bake lightmaps samples/my-game --model models/town.glb --mixed Sun
```

- The light itself stays in the file, and the renderer draws it in every frame, with its highlights and on everything that moves.
- The light that bounces off the surfaces goes into the lightmaps.
- The shadows that the still surfaces throw go into a second image, the shadow mask. It holds how much of the lamp each texel sees, from 0 to 1.

The lights of a model cast no shadow maps until the app asks. Turn them on for the shadows of what moves:

```lua
local town = assets.load('models/town-lit.glb'):instantiate(tree)
town:find('Sun'):component('light3d'):set('castsShadows', true)
```

Up to the shadow distance the shadow maps hold every shadow, those of the walls and those of the walkers. Over the last part of that distance they fade into the shadow mask, which holds the shadows of the walls from there on. So no wall throws its shadow twice. A point or spot light without a shadow map, because it casts none or the shadow atlas is full, takes its shadows from the mask everywhere.

An image has four channels, so at most four mixed lights reach one place. Lights that share no surface share a channel, so a street takes a hundred mixed lamps. When the reach of a fifth light overlaps the reach of four others, the bake stops and names them. Channels belong to one file: when two baked files stand in one world, the light of one file reads its own channel on the surfaces of the other too, so give those lights [layers](lighting.md#lights-of-some-layers) that keep them on their own file.

Three more limits hold:

- What moves takes no shadow from the mask. A walker past the shadow distance stands in the light of the lamp, also behind a wall.
- A mixed light stays where it was. The app may dim it and tint it, but its bounces stay as they were baked. The bake refuses one that an animation moves or changes.
- A mixed light casts its other shadows by the [shadow method](lighting.md#shadow-volumes) `'map'`. Another method raises an error.

The option `shadowMask` of a [light](../lua-api/graphics3d.md#lightinstance3d) names its channel, `'red'`, `'green'`, `'blue'` or `'alpha'`, and the option `shadowMask` of a [material](materials.md#relief-details-and-baked-light) its image. A model sets both.

## Light for what moves

A walker takes no lightmap, since each step puts it in other light. The same command bakes two more things into the file for it:

```sh
haylen app bake lightmaps samples/my-game --model models/house.glb --light-probes --reflection-probes --room Kitchen --room Hall
```

- The option `--light-probes` bakes a [grid of light probes](light-probes.md). A character, a door or a particle that takes light then takes the light of the place where it is, such as the red that the wall beside it throws back.
- The option `--reflection-probes` bakes what a room looks like into a [reflection probe](reflection-probes.md#baked-reflections). A smooth floor, a car or a glass then mirrors the room and not the sky.

Name each room with `--room`, by the node that holds its walls. The option repeats. The bake looks for the walls from a clear place in the room and lays the box of the probes against them, so the light of one room ends within 25 centimeters past its walls, about their thickness, and a floor mirrors the walls where they stand. A chair in front of a wall or a window in it does not move the box. On a side without a wall, such as the open front of a stage, the box ends where the meshes of the room end. Without `--room`, one box stands around the whole scene, which fits a yard or a level of one hall.

```text
Baked 5 by 3 by 6 light probes in the room "Kitchen", a box of 5.6 by 2.8 by 7.1 meters.
Baked a reflection probe with faces of 128 pixels in the room "Kitchen", a box of 5.6 by 2.8 by 7.1 meters.
```

The probes of a grid stand at most `--probe-spacing` meters apart, 1.5 by default. A probe that ends up inside a wall or a cupboard counts for nothing, and the light there comes from the probes beside it. A grid holds at most 64 probes along an axis and 16384 in all, and a room that takes more stops the bake with the numbers of the room. The option `--probe-resolution` is the side of a face of a reflection probe in pixels, 128 by default. Raise it to 256 for a room with a mirror.

The app loads the file as before. Each room becomes a node of the model, with a `lightProbeGrid3d` or a `reflectionProbe3d` component, so nothing captures the world while the app runs:

```lua
local house = assets.load('models/house-lit.glb'):instantiate(tree)
house:find('Light probes of Kitchen'):component('lightProbeGrid3d'):set('intensity', 1.2)
```

Three things to know:

- The grid holds the bounced light and the direct light of the baked lamps. It leaves out the direct light of a [mixed light](#mixed-lights), which the renderer draws on a walker itself.
- The baked lamps give a walker soft light without a shadow of its own on the floor. Make the lamp mixed whose shadow matters.
- What moves is in neither of them, so no mirror shows the walkers. The [reflections of the screen](post-processing.md) add them where the view sees them.

## Normal maps in baked light

A lightmap holds how much light reaches a flat texel, so the bricks of a normal map look flat in it. The option `--directional` keeps one more image with the mean direction that the light of each texel comes from, and how much of the light agrees on it. The renderer turns the baked light by the normal maps with it: the side of a brick that faces the window grows brighter, and the other side darker. In light from every side, both stay as they are.

The option shades the diffuse light alone. Baked lamps give no highlights, with it or without it, so make a lamp mixed whose highlight matters.

The option `--bicubic` changes how the renderer blends the texels. It smooths the steps of the light that show on a wall close to the camera, for four reads of each image in place of one. The bake writes both choices into the materials, as `lightMapDirection` and `lightMapBicubic`.

## One material for many copies

A hundred columns share one mesh and one material, but each stands in light of its own. So the lightmap gives each copy a part of the image, and each copy knows its place there: the corner of its part and the size of the part, in shares of the image. The renderer reads the light at `uv1 * size + corner`, so all the columns still draw together.

The bake writes the places, and a model gives them to its nodes. An app that makes lightmaps of its own sets them itself, as the property `lightMapPlace` of a [mesh instance](../lua-api/graphics3d.md#meshinstance3d) or of the `mesh3d` component of a node, or as the list `lightMapPlaces` of a [batch](surfaces.md#batches):

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local left = world:add({mesh = column, materials = {stone}, transform = leftPlace, lightMapPlace = m.vec4(0, 0, 0.5, 1)})
local right = world:add({mesh = column, materials = {stone}, transform = rightPlace, lightMapPlace = m.vec4(0.5, 0, 0.5, 1)})
print(left.lightMapPlace, right.lightMapPlace)
```

The default place is `Vec4(0, 0, 1, 1)`, the whole image. A size of 0 says that the image holds no light of the copy, which then takes the ambient light as a surface without a light map does. The shaders of an app do not see the place, and it takes none of the [attributes of instances](surfaces.md#attributes-of-instances). The [copies that a compute program writes](surfaces.md#batches-written-by-compute-programs) hold no place, since they move, so an instance that draws them raises an error for any place but the whole image.

The parts of an image lie side by side with a border of two texels. An image that shrinks far away would blend the parts into each other, so the materials of a baked file read no level smaller than half of the image, through the option `lightMapMaxLod = 1` of the material. Set the same option for an image of parts that you pack yourself.

A model that loads with [`mergeStatic`](models.md#loading-a-model) joins its baked meshes too, each with its own part of the image.

## Baking while the app runs

A level that the app builds itself, such as a dungeon of a new shape in every game or a house that the player furnished, has no file to bake ahead. Such an app bakes on the device of the player, behind a loading screen or while the game goes on. The function [`graphics3d.bakeLightmapAsync`](../lua-api/graphics3d.md#graphics3dbakelightmapasyncinstance-progress-options) takes a mesh that stands in a world and gathers its light on the GPU, a few paths of light in each frame:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local tools = graphics3d.meshTools

local Hall = {}

-- Gives a mesh coordinates of its own in a lightmap, and tells the size of the image that fits it.
function Hall.prepare(data)
    local unwrapped = tools.unwrap(data, {resolution = 256, padding = 4})
    return graphics3d.newMesh(unwrapped.mesh), unwrapped.width, unwrapped.height
end

function Hall:load()
    local world = graphics3d.renderWorld(scene.world(self))
    local mesh, width, height = Hall.prepare(graphics3d.primitives.box({size = m.vec3(6, 3, 6), inward = true}))
    local plaster = graphics3d.newMaterial({roughness = 0.9})
    local hall = world:add({mesh = mesh, materials = {plaster}})
    local lamp = world:addLight({type = 'point', position = m.vec3(0, 2.5, 0), intensity = 20, castsShadows = true})

    local light = graphics3d.bakeLightmapAsync(hall, function(share)
        print(string.format('Baking the light, %d%%', math.floor(share * 100)))
    end, {width = width, height = height, baked = {lamp}, owner = self}):await()

    -- The lightmap holds the light of the lamp now, so the lamp leaves.
    world:removeLight(lamp)
    plaster.mapTexture = graphics3d.newMapTexture({tools.encodeLightmap(light, 8)})
    plaster.lightMap = {layer = 1, texCoord = 1}
end

return Hall
```

The bake takes the world as it is:

| Light | What the lightmap holds of it |
| --- | --- |
| A lamp, a sun or an area light of the list `baked` | All of its light, straight from the light and from every bounce. |
| Such a light in no list | Only what bounces. The light goes on lighting the surface itself while the app runs, so it may move a little or flicker without a wrong shadow in the image. |
| A light of the list `realTime` | Nothing, such as the torch that the player carries. |
| An ambient or a hemisphere light of the world | All of its light, unless the list `realTime` names it. A name in `baked` changes nothing. |
| The sky of the world and the surfaces that glow | All of their light. Drifting clouds leave their mean on the light of the sun and the moon, since they move on after the bake. |

A light of the list `baked` must not light the mesh again afterwards. Remove it, or give it `layers` that only what moves shares, so a character still takes its light. The environment of a camera stays out, since a lightmap serves every camera.

Follow these rules for a good bake:

- Keep the world still until the promise resolves, or leave out what moves. Give what moves a layer of its own and name the others in `layers`, and it throws no shadow into the image that would stay behind.
- Set `castsShadows` of the lights. A light without shadows shines through walls in the bake as it does on the screen.
- Bake one image for each mesh. Several meshes bake one after another, so ask for all of them at once and wait for each promise. The copies of a [batch](surfaces.md#batches) take one bake each, which the option `copy` names.
- Start with the 256 samples of the default. A small surface that glows in a large room and a room that light enters through a small window need more. The bake smooths the noise that is left, never across a crease or the edge of a surface.
- Keep the image small on a phone and in a browser, from 512 to 1024 texels a side, and split a larger place into several meshes with an image each. A computer has the memory for 2048 a side.
- Set `frameTime` to `0.1` or more behind a loading screen, where slow frames harm nobody, and the bake ends sooner. Keep the default while the player plays.

The light comes back finished: the bake spreads it over the empty texels around each piece of the mesh and makes both sides of a seam alike, so the image goes straight into `meshTools.encodeLightmap`. An app that writes the image with `image:encodePng` into its [storage](../core/storage.md) bakes once and loads it at the next start.

The bake needs what [path tracing](path-tracing.md#cameras-and-devices) needs, compute programs with 8 storage buffers, which WebGL2 and OpenGL ES lack. The promise then rejects with the code `unsupported`, and the app keeps its lights in real time or takes a [grid of light probes](light-probes.md). The function `graphics3d.capabilities().features.pathTracing` tells it ahead. An app that lists its [features of 3D](rendering.md#features-of-3d) names `pathTracing` for it.

An app that computes the light in another way brings it to a material with the [tools of meshes](meshes.md#baking-a-lightmap).

From C++, `Renderer3D::bakeLightmap` takes the world, the instance and a `haylen::graphics3d::LightmapBake3D` of `haylen/3d/graphics/LightmapBake3D.hpp`, and hands the callback the light as a `LightmapBake3D::Result`, whose texels `MeshTools3D::encodeLightmap` takes. `Graphics3DPlugin::getInstance` and `getLightInstance` give the instances of the components of nodes:

```cpp
renderer.bakeLightmap(world, hall, {.width = 256, .height = 256, .baked = {lamp}}, [this](const core::Result<LightmapBake3D::Result>& lightmap) {
    if (!lightmap.isOk()) {
        core::Log::warning("The hall keeps its lights in real time. {}", lightmap.getFailure().message);
        return;
    }

    const LightmapBake3D::Result& light = lightmap.getValue();
    show(MeshTools3D::encodeLightmap(light.width, light.height, light.texels, 8.0F));
}, {}, getLifetime());
```

The image holds light as RGBM: the light is the color times the fourth power of the alpha times the `lightMapRange` of the material. So one image of 8 bits holds a wall right beside a lamp and the dark corner of the same room, thousands of times darker, without bands. Pass the brightest light of the map as the `range`, since `encodeLightmap` cuts what is brighter.

## What lightmaps cost

- A lit surface reads one layer of the map texture of its material, whose slot the [layers and details](materials.md#relief-details-and-baked-light) of the material share. A lightmap takes no texture slot of its own, also on WebGL2, whose surfaces read at most 16 textures. The direction and the shadow mask are layers of the same map texture, so they work the same on every device.
- The layers of a map texture share one size. A material with a lightmap and other maps, such as a clear coat, therefore keeps all of them at the size of the largest one.
- A bake while the app runs keeps the tree of the triangles of the world on the GPU until it ends, as [path tracing](path-tracing.md#what-it-costs) does, and tells `progress` how far it is.
- A bake while the app runs takes about 55 MB of memory of the processor for each million texels of its image, and about 90 MB while it takes out the noise at the end: 90 MB for an image of 1024 by 1024 texels and 1.5 GB for one of 4096 by 4096. Meshes that wait for their turn take none of it.
- Workers place the texels on the mesh at the start of a bake and take out the noise at the end, so the frames go on. A web page has one thread, so there the start and the end each take one long frame, which grows with the texels. Bake behind a loading screen there, or keep the image at 512 texels a side.
- A page of 2048 by 2048 texels takes 16 MiB in memory, or 21 MiB with its smaller levels. A wall of 3 by 4 meters takes about 48 by 64 texels at the default density. The option `--directional` adds a second image of that size, and mixed lights a third one.
- Each of the three images takes one read for a pixel, or four with `--bicubic`, so a lit pixel reads from 1 to 12 texels of baked light.
- A light probe takes 108 bytes in the file, and a reflection probe of 128 pixels the PNG images of its six faces. The probes cost a frame what [light probes](light-probes.md#what-a-grid-costs) and [reflection probes](reflection-probes.md#what-probes-cost) cost that the app adds itself, without their captures.
- A light probe takes the bake as long as 16 texels, and a reflection probe as long as the pixels of its faces.
- The bake holds each page in full precision, which takes 64 MiB on the machine that bakes for a page of 2048 texels and 1 GiB for one of 8192, and several times that while it finishes a mesh that fills such a page alone.
- The vertex stage reads one texel for each vertex of a copy that has a place of its own.
- The lightmaps of the file are PNG images, which the build leaves as they are: a profile of [`models`](models.md#images) skips the ones inside the file, and a rule of `textures` skips the ones that a `.gltf` file names beside it. The compressed formats of a profile, UASTC, ETC1S, ASTC and BC7, store blocks of 4 by 4 texels. A small error of the alpha changes the light four times as much, so dark corners would show blocks up to 30 percent too bright or too dark.
