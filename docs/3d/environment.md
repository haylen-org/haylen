# 🌅 3D environments

This guide covers the environment of a 3D world: the sky that lies around everything, the light that this sky gives every surface, its reflection in smooth and metal surfaces, and the background that a view shows behind its surfaces. The lights that stand in the world, such as a sun, a lamp or a spot, are the subject of the [lighting guide](lighting.md), and the [materials guide](materials.md#how-surfaces-reflect-light) shows how a surface adds every light up.

## What an environment is

An environment is the world around a scene, seen from far away. Think of a car in a showroom: the walls, the windows and the lamps of the room light the car from every side, and its paint mirrors them. An environment gives a 3D scene the same thing without a light for every window. It has four parts:

- The sky, where the light comes from: one color, a panorama, a cube, a procedural sky of a sun or one of the skies that the engine makes.
- The ambient light, the soft light that reaches a surface from every side of the sky.
- The reflection, the sky that a surface mirrors, sharp on a mirror and blurred on rough plastic.
- The background, what a view shows behind its surfaces when its camera clears to the environment.

An environment is a value of the type `Environment3D` of `haylen.lighting3d`, which a render world or a camera takes. The camera wins, so one world can show a sunny sky in the main view and a studio in the view of an inventory. Copies of an environment share one state, so a change through one copy reaches every world and camera that holds it.

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world.environment = lighting3d.newEnvironment({sky = 'procedural', intensity = 1.5})

local camera = graphics3d.newCamera({clear = 'environment'})
```

The camera clears to `'environment'` to show the sky behind the surfaces. A camera that clears to a color still lights its surfaces with the environment, so a game can light a scene with a sky and keep a plain background.

## Skies

The option `sky` picks where the light comes from:

| Sky | What it shows |
| --- | --- |
| `color` | One color from every side, the `color` of the environment. |
| `panorama` | A flat `texture` that covers the whole sphere, twice as wide as it is tall, whose rows run from straight up to straight down and whose middle column looks along negative `z`. |
| `cube` | A cube `texture` of six faces in the order +X, -X, +Y, -Y, +Z and -Z. |
| `faces` | Six square flat `faces` in the same order, each what a camera at the middle sees along its axis with a field of view of 90 degrees and its up along +Y, or along -Z for +Y and +Z for -Y, such as the faces of a sky captured from the scene. |
| `procedural` | A sky of a sun over a ground: the `zenithColor` overhead, the `horizonColor` at the horizon, the `groundColor` below it, and a sun disk of `sunRadius` radians whose light travels along `sunDirection` with `sunIntensity`. |
| `studio` | A soft gray dome with a large softbox above and in front, a strip light on each side and a dim fill behind, so a product shows broad, clean highlights from every side. |
| `debug` | One color for each face of the cube, so a reflection shows which way each direction of the sky points. |

The `intensity` scales the light of every sky, in the units that the exposure of a view takes, which are nits under a [physical camera](cameras.md#physical-cameras). The `rotation` is a quaternion of length one that turns the whole sky, so the sun of a panorama moves without editing the image and a sky can tilt as well as turn around the up axis. The views turn the sky as they read it, and its ambient light and its reflections turn with it, so a sky that turns slowly over a day bakes nothing. Colors are sRGB, and the textures keep their own color space, linear for an image of high dynamic range and sRGB for a photo.

A panorama of high dynamic range, such as a photo of a sky in a Radiance `.hdr` file, keeps the true brightness of the sun and the clouds, so the sun casts a sharp highlight and the sky a soft fill. The asset `texture` loads it as linear half floats. The two edges of the image meet behind the middle without a seam.

The side of a face of the sky is the `resolution` of the environment, and a large panorama holds many texels for each of its pixels. The bake reads the mip level whose texels are as large as those pixels, so a small bright sun keeps its light at any resolution. The filter `linear` keeps the mip levels, and a texture made with `mipmaps = false` loses the light of the texels between the pixels of the sky.

```lua
local assets = require('haylen.assets')
local lighting3d = require('haylen.lighting3d')

local harbor = assets.texture('skies/harbor.hdr', {filter = 'linear'})
world.environment = lighting3d.newEnvironment({sky = 'panorama', texture = harbor})
```

### OpenEXR images

Many panoramas of high dynamic range come as OpenEXR `.exr` files. No device reads OpenEXR, so the build of an app converts each one into a KTX2 texture of the same name in the folder `prepared/<platform>/` of the build folder of the app, `skies/harbor.exr` into `skies/harbor.ktx2`, and the app loads that texture, which its package carries at the path of the image. The model tool `haylen-model` of the desktop SDK does it whenever the app builds, runs, serves or makes a release, and the development server does it again whenever a run saves the image. The texture holds the linear light of the image as half floats, with mip levels that average the light, in a KTX2 file whose levels Zstandard compresses. A profile of `textures` that a rule gives the image encodes it into the formats of the profile instead, such as `astc` or `uastc`, as [encoding textures](../graphics/rendering.md#encoding-textures) explains. The package of the app carries the texture and leaves the image out.

The conversion reads the first part of the file. Its channels `R`, `G` and `B` give the color and `A` the alpha, which is 1 without it. OpenEXR keeps colors multiplied by their alpha, so the conversion divides them by it, as every texture keeps its colors, and the smaller mip levels weigh each color by its alpha. An alpha that a half float rounds to 0 counts as 0, and its color stays as light that adds up. An image of the luminance `Y` alone is gray, and an image of luminance and chroma comes back to its colors. A file that declares the chromaticities of other primaries, such as those of ACES, moves its light to the primaries of sRGB, and adapts its white point to the white of sRGB. A value that is not a number, is infinite or is larger than `1e24`, an image without those channels, an image of deep samples, an image longer than 16384 pixels on a side and an image whose texture would take more than the 1 GiB of a texture stop the build with a sentence that names the file.

```lua
local assets = require('haylen.assets')
local lighting3d = require('haylen.lighting3d')

-- The build converted `content/skies/dusk.exr` into `content/skies/dusk.ktx2`.
local dusk = assets.texture('skies/dusk.ktx2', {filter = 'linear'})
world.environment = lighting3d.newEnvironment({sky = 'panorama', texture = dusk})
```

A texture that loads the `.exr` file itself fails with a sentence that names the `.ktx2` texture to load instead. An image converts again only when it, its profile or the model tool changed.

A cube sky comes from a KTX2 file of six faces, such as one that a tool of textures saved in half floats, which the asset `texture` loads as a cube with the levels it holds.

```lua
local courtyard = assets.texture('skies/courtyard.ktx2', {filter = 'linear'})
world.environment = lighting3d.newEnvironment({sky = 'cube', texture = courtyard})
```

## Ambient light

The option `ambient` picks where the soft light from every side comes from:

| Ambient | Light |
| --- | --- |
| `sky` | The sky itself, so a blue sky tints the shadows blue and a sunset warms them. The default. |
| `color` | The `ambientColor` from every side. |
| `hemisphere` | A gradient from the `ambientColor` above to the `groundColor` below, as the open sky over a field. |
| `harmonics` | The nine spherical harmonics of the `ambientHarmonics`, such as the light of a room that a runtime of augmented reality estimates, which the views of its session take by themselves, as the [guide of augmented reality](../xr/augmented-reality.md#the-light-around-the-person) explains. |

The `ambientIntensity` scales the ambient light and the `reflectionIntensity` scales the reflection, apart from each other and from the background, so an artist can dim the reflections of a scene without darkening it. The ambient light of a `color` or `hemisphere` environment does not take the `intensity` of the sky, so the sky and the fill light of a scene are set apart. The occlusion texture of a material and the ambient occlusion of the screen darken this light in creases, as they darken the light of ambient and hemisphere lights.

The test `L3D-003` of the [test project](../../samples/tests/README.md) shows four balls, from a mirror to matte plaster, under each kind of sky and each source of colors of the ambient light, with every factor to set.

## Reflections

A surface mirrors the sky around it by its roughness. A mirror shows the sky sharp, and a rough surface shows it blurred, since its microscopic facets spread the light that reaches it. The share of the sky that a surface sends to the eye grows at grazing angles, as the edge of a lake mirrors more of the sky than the water under your feet. The renderer reads that share from a table of the reflection of GGX that the engine embeds, by the roughness and the angle of the view, and the clear coat of a material mirrors the sky once more at the roughness of its coat. Inside a room the sky is the wrong thing to mirror, and [reflection probes](reflection-probes.md) give the surfaces there the room itself.

### The reflection environment of a material

A material can mirror an environment of its own instead of the environment of its view. Its `reflectionEnvironment` takes the place of the environment of the view for the reflections of the surface and for the sky that shows through a transmissive surface, while the ambient light stays that of the view. A car in a showroom mirrors the soft lights of the studio while the sun of the scene lights it, and a gem mirrors a bright studio that the scene around it does not show. The renderer bakes the environment of a material once, as it bakes the environment of a world, and every material that names the same environment shares that bake. The reflection environment reaches only a material that shows a sky, so a material of a [model](materials.md#models-of-a-material) that reflects none raises an error unless it has an [environment mapping](materials.md#environment-mapping).

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')

local studio = lighting3d.newEnvironment({sky = 'studio', reflectionIntensity = 1.5})
local paint = graphics3d.newMaterial({
    baseColor = '#B3261E',
    metallic = 0.6,
    roughness = 0.2,
    clearcoat = 1,
    reflectionEnvironment = studio,
})
```

## Backgrounds

The `background` of an environment is what a view that clears to `'environment'` shows behind its surfaces. It takes its own `blur`, from 0, sharp, to 1, as blurred as the roughest reflection, its own `intensity` and its own `rotation`, a quaternion that turns the background before the rotation of the sky turns it. A product shot keeps a sharp studio in the reflections of a watch and a soft blur behind it, so the eye stays on the watch.

```lua
local environment = lighting3d.newEnvironment({
    sky = 'studio',
    background = {blur = 0.6, intensity = 0.4},
})
```

## Environments on nodes

A scene built of [nodes](nodes.md) gives its world an environment through the `environment3d` component, so the sky lives in the scene with everything else. The node that holds the component turns the sky: the whole rotation of the node turns the sky after the `rotation` of the environment, and the views turn the sky as they read it, so turning the node never bakes. The first component of a tree whose node is on and that holds an environment wins, so a scene switches from day to night by turning one node off and another on. Once no component is on, the world has no environment again.

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local day = tree:add({name = 'day', rotation = m.fromAxisAngle(m.up(), 1.2)})
graphics3d.setEnvironment(day:addComponent('environment3d'), lighting3d.newEnvironment({sky = 'procedural'}))
```

The render world keeps that rotation in its `environmentRotation`, a quaternion, which an app also sets itself, so two worlds that share one environment show its sky turned apart. A camera with an environment of its own takes the `rotation` of that environment alone.

## Skies captured from the scene

A sky can come from the scene itself, so a shiny car in a garage reflects the walls, the lamps and the open door around it instead of a sky far away. The function [`graphics3d.captureSkyAsync`](../lua-api/graphics3d.md#graphics3dcaptureskyasyncworld-camera-environment-options) draws the world six times in the next frame from the position of a camera, once along each axis of the world with a field of view of 90 degrees, into images of half floats, and the environment becomes a `faces` sky of those images with its other options as they were. The views of the capture keep the settings of the camera, such as its layers, its clear and its near and far planes, and leave out its turn, its exposure, its post chain with the tone mapping, its effects of the screen and its antialiasing, so the faces hold the light of the world as the views that read the environment take it. The promise answers with the environment once it holds the faces, and the next frame bakes them as it bakes every sky.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')

local probe = graphics3d.newCamera({position = m.vec3(0, 1.2, 0)})
local garage = lighting3d.newEnvironment()
async.spawn(function()
    car.camera.environment = graphics3d.captureSkyAsync(world, probe, garage, {resolution = 128}):await()
end)
```

A sky holds one place for the whole world, while a [reflection probe](reflection-probes.md) gives its light to the surfaces of one room and captures by itself. A capture costs six views in one frame, so an app captures again only when the scene around the probe changes, such as when a door opens, or when the event [`graphicsRestored`](../lua-api/graphics.md#events) tells that the GPU lost the images. The C++ function is `Renderer3D::captureSky` of `haylen/3d/graphics/Renderer3D.hpp`, which takes the same world, camera, environment and options and calls its callback with an empty sentence once the environment holds the faces.

## How the renderer bakes an environment

The renderer turns each environment into three things the first time a view draws it and after each change of its sky:

- A cube of the sky in half floats, with faces of `resolution` pixels, 256 by default, a power of 2 from 16 to 2048.
- A cube of the reflection, whose mip levels hold the sky filtered by the reflection of GGX at a roughness that grows with each level, so a surface reads its reflection in one lookup.
- The ambient light as nine spherical harmonics, a few numbers that describe a blurred sky, which the surfaces read without a texture.

A bake draws a few dozen small passes in one frame. The renderer keeps the bake of an environment for as long as a view draws it and lets it go 120 frames after the last view that drew it. A change of the rotation, of the intensities or of the background applies at once without a bake. A change of the ambient light of `color` or `hemisphere` computes its harmonics on the CPU, and a change of the ambient light of the sky reads them back from the GPU a few frames later. While that read waits, the frame counts as incomplete, so the splash screen and a screen of the navigation wait for it.

A device that draws, filters or makes the mip levels of no images of half floats draws its views without their environments, and the log says so once.

## Environments from C++

The C++ type is `lighting3d::Environment3D` of `haylen/3d/lighting/Environment3D.hpp`. Its options are a plain struct, and `Environment3D::create` checks them with the sentences that the [reference](../lua-api/lighting3d.md#errors) lists.

```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"

using haylen::lighting3d::Environment3D;

Environment3D::Options options;
options.sky = Environment3D::Sky::Procedural;
options.ambient = Environment3D::Ambient::Hemisphere;
options.ambientColor = haylen::math::Color::fromHex(0x9DB8D9FF);
options.groundColor = haylen::math::Color::fromHex(0x4A4036FF);
world.setEnvironment(Environment3D::create(options));
```

A camera takes an environment of its own in its field `environment`, and `Camera3D::Clear::Environment` shows its background.

The 3D graphics plugin holds the `environment3d` component type, which `Graphics3DPlugin::getEnvironmentType` returns, and `Graphics3DPlugin::setEnvironment` gives a component its environment. `RenderWorld3D::setEnvironmentRotation` turns the sky of one world.

```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"

haylen::graphics3d::Graphics3DPlugin& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const haylen::nodes::Component component = node.addComponent(graphics.getEnvironmentType());
graphics.setEnvironment(component, Environment3D::create(options));
```
