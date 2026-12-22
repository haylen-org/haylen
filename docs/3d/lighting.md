# 💡 Lighting

This guide covers the environment of a 3D world: the sky that lies around everything, the light that this sky gives every surface, its reflection in smooth and metal surfaces, and the background that a view shows behind its surfaces. The lights that stand in the world, such as a sun, a lamp or a spot, are instances of a render world, which the [render worlds guide](render-worlds.md) explains, and the [rendering guide](rendering.md#how-surfaces-reflect-light) shows how a surface adds every light up.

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
| `procedural` | A sky of a sun over a ground: the `zenithColor` overhead, the `horizonColor` at the horizon, the `groundColor` below it, and a sun disk of `sunRadius` radians whose light travels along `sunDirection` with `sunIntensity`. |
| `studio` | A soft gray dome with a large softbox above and in front, a strip light on each side and a dim fill behind, so a product shows broad, clean highlights from every side. |
| `debug` | One color for each face of the cube, so a reflection shows which way each direction of the sky points. |

The `intensity` scales the light of every sky, in the units that the exposure of a view takes, which are nits under a [physical camera](cameras.md#physical-cameras). The `rotation` turns the sky around the up axis in radians, so the sun of a panorama moves without editing the image. Colors are sRGB, and the textures keep their own color space, linear for an image of high dynamic range and sRGB for a photo.

A panorama of high dynamic range, such as a photo of a sky in a Radiance `.hdr` file, keeps the true brightness of the sun and the clouds, so the sun casts a sharp highlight and the sky a soft fill. The asset `texture` loads it as linear half floats.

```lua
local assets = require('haylen.assets')

local harbor = assets.texture('skies/harbor.hdr', {filter = 'linear'})
world.environment = lighting3d.newEnvironment({sky = 'panorama', texture = harbor})
```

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

The `ambientIntensity` scales the ambient light and the `reflectionIntensity` scales the reflection, apart from each other and from the background, so an artist can dim the reflections of a scene without darkening it. The ambient light of a `color` or `hemisphere` environment does not take the `intensity` of the sky, so the sky and the fill light of a scene are set apart. The occlusion texture of a material and the ambient occlusion of the screen darken this light in creases, as they darken the light of ambient and hemisphere lights.

## Reflections

A surface mirrors the sky around it by its roughness. A mirror shows the sky sharp, and a rough surface shows it blurred, since its microscopic facets spread the light that reaches it. The share of the sky that a surface sends to the eye grows at grazing angles, as the edge of a lake mirrors more of the sky than the water under your feet. The renderer reads that share from a table of the reflection of GGX that the engine embeds, by the roughness and the angle of the view, and the clear coat of a material mirrors the sky once more at the roughness of its coat.

## Backgrounds

The `background` of an environment is what a view that clears to `'environment'` shows behind its surfaces. It takes its own `blur`, from 0, sharp, to 1, as blurred as the roughest reflection, its own `intensity` and its own `rotation`, which adds to the rotation of the sky. A product shot keeps a sharp studio in the reflections of a watch and a soft blur behind it, so the eye stays on the watch.

```lua
local environment = lighting3d.newEnvironment({
    sky = 'studio',
    background = {blur = 0.6, intensity = 0.4},
})
```

## How the renderer bakes an environment

The renderer turns each environment into three things the first time a view draws it and after each change of its sky:

- A cube of the sky in half floats, with faces of `resolution` pixels, 256 by default, a power of 2 from 16 to 2048.
- A cube of the reflection, whose mip levels hold the sky filtered by the reflection of GGX at a roughness that grows with each level, so a surface reads its reflection in one lookup.
- The ambient light as nine spherical harmonics, a few numbers that describe a blurred sky, which the surfaces read without a texture.

A bake draws a few dozen small passes in one frame. The renderer keeps the bake of an environment for as long as a view draws it and lets it go 120 frames after the last view that drew it. A change of the intensities or of the background applies at once without a bake. A change of the ambient light of `color` or `hemisphere` computes its harmonics on the CPU, and a change of the ambient light of the sky reads them back from the GPU a few frames later. While that read waits, the frame counts as incomplete, so the splash screen and a screen of the navigation wait for it.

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
