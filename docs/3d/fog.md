# 🌫️ 3D fog

This guide covers the fog of a 3D world: the haze that hides what lies far from the eye, the mist that lies low over the ground, the glow around the sun, the shafts of light and the lamps in it, how surfaces, transparent things and the sky take it, and a fog of one camera alone.

## What a fog does

Look at hills on a hazy day. The near ones keep their colors, and each row behind them turns paler until the last one is almost the color of the sky. The haze does two things on the way from a hill to the eye: it takes away a part of the light of the hill, and it puts light of its own in place of it. A fog of Haylen does the same with every pixel. An [atmosphere](environment.md#the-air-over-far-surfaces) lays its clear air over far surfaces by itself, and a fog adds to it. It gives a scene depth, hides the edge of a world that ends, and sets a mood with one value.

A fog is a value of the type `Fog3D` of `haylen.lighting3d`, which a render world takes in its property `fog`. Copies of a fog share one state, so a change through one copy reaches every world and camera that holds it.

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world.fog = lighting3d.newFog({color = '#B8C4CF', density = 0.02})
```

The `density` is the share of the light that each meter takes away. With `0.02`, a surface 50 meters away keeps about a third of its light, and one 150 meters away about a twentieth. Setting `fog` to `nil` clears the air again.

The fog is one formula that the fragment stage works out for each pixel of each surface, so it keeps no image and runs on every device alike, and a [volumetric](#shafts-shadows-and-lamps-in-the-fog) one adds what the formula cannot tell. Only the background takes a draw of its own. A perspective camera measures the fog from its eye, a camera with an `orthographic` projection from its plane, and each eye of a stereo view from its own place.

## How a fog closes with the distance

The option `falloff` picks the curve:

| Falloff | How it hides |
| --- | --- |
| `exponential` | Each meter takes the same share of the light that is left, as real fog does. |
| `exponentialSquared` | What is near stays clearer, and what is far closes faster behind it. |
| `linear` | Nothing up to `startDistance`, then evenly more until `endDistance`, where the fog hides all that it can. |

The `startDistance` holds for every falloff, so a view from above keeps the ground under it clear. The `maxOpacity` is the most that the fog ever hides, such as `0.8` for a scene whose far towers must stay readable.

```lua
world.fog = lighting3d.newFog({falloff = 'linear', color = '#DCE6EE', startDistance = 40, endDistance = 200, maxOpacity = 0.9})
```

## Mist over the ground

A fog with a `heightFalloff` above 0 is as dense as `density` at the height `height`, thins out above it and grows denser below it. The falloff is the share that it thins out by in each meter, so with `0.5` the fog holds about 60 percent of its density one meter up and 8 percent five meters up. A look across a valley crosses much of the mist, and a look down from a hill crosses little of it, since the formula follows the whole way of each ray.

```lua
world.fog = lighting3d.newFog({color = '#C7D3CF', density = 0.15, height = 0, heightFalloff = 0.4})
```

The `height` is a height of the world, so the mist stays in its valley while the [origin of the world](coordinates.md) follows the camera. A linear fog is the same at any height.

## The light of a fog

The fog shines with its `color` times its `intensity`, in the units that the exposure of a view takes, like the light of an [environment](environment.md). Three options let it follow the scene:

- The share `environment` of that light comes from the environment of the view, from the side that each ray looks toward, so a fog under an evening sky turns warm in the west and blue in the east. A fog with [`volumetric`](#shafts-shadows-and-lamps-in-the-fog) takes the light of the [light probes](light-probes.md#the-light-of-a-grid-in-the-fog) around it instead where a grid of them stands.
- The share `scattering` of the light of the sun shines through the fog. The sun is the strongest directional light that the view takes.
- The `anisotropy` tells where that light goes: above 0 it goes on along its way, so the fog glows around the sun, near 0 it goes to every side, and below 0 it goes back toward the sun.

```lua
world.fog = lighting3d.newFog({color = '#FFFFFF', density = 0.03, environment = 1, scattering = 0.8, anisotropy = 0.7})
```

The glow has no shadows: the fog shines behind a wall as much as beside it. The next section adds them.

## Shafts, shadows and lamps in the fog

Think of a dusty attic with one window. The sun draws a bright beam through the air, and the air around the beam stays dark. A `volumetric` fog shows that. It asks at many points between the eye and the scene which light arrives there, with its shadow, so the light itself becomes visible in the air: shafts between trees, the cone of a street lamp, the beam of a torch.

```lua
local m = require('haylen.math')

world.fog = lighting3d.newFog({
    color = '#000000',
    density = 0.05,
    scattering = 1,
    anisotropy = 0.5,
    volumetric = true,
    volumetricDistance = 60,
})

world:addLight({type = 'spot', position = m.vec3(0, 5, 0), direction = m.vec3(0, -1, 0), intensity = 400, castsShadows = true, fogIntensity = 2})
```

Every directional, point, spot, rectangle and disk light of the view shines in it, with its shadow maps, its [cookie](lighting.md#light-cookies) and its [profile](lighting.md#light-profiles). An ambient or hemisphere light has no direction to come from, so the `color` and the `environment` of the fog stand for it. The `fogIntensity` of a light scales its share: `0` keeps a fill light out of the fog. Under water with [caustics](surfaces.md#caustics), the sun reaches the fog through the bright lines of the waves, so they stand in the water as shafts of light. Under a layer of [clouds](environment.md#clouds), it reaches the fog through their gaps.

The fog needs a `scattering` above 0, since a fog that scatters nothing has no light to show but that of the [light probes](light-probes.md#the-light-of-a-grid-in-the-fog) around it. It needs a `density` too, so a clear night with a visible beam takes a thin fog with a black `color`.

### How the grid works

The view cuts the space in front of the camera into a grid: squares of 16 by 16 pixels across the image, and 64 slices along the distance at the quality `high`, thin near the camera and thicker far from it. A compute program works out the light in each cell, and a second one adds the cells up from the eye on. A surface then reads the fog in front of it with a few reads, whatever the count of the lights.

- The grid ends at `volumetricDistance`. Behind it the formula goes on with the glow of the sun, so the fog never stops. A shorter distance gives thinner slices and sharper shafts.
- A beam narrower than a cell looks soft. The `fog` of the [quality](rendering.md#quality) sets the size of the cells and the count of the slices, and `volumetricFog` of `graphics3d.capabilities().features` tells whether the device runs the grid.
- With an antialiasing that gathers frames, such as `temporal`, the points move inside their cells in every frame, and each cell keeps most of the light of the frames before. The shafts then show more detail than the cells hold, and a light that moves fast leaves a short trail. Without one nothing moves, so a still view shows the same image in every frame.
- A stereo view fills a grid for each eye, so the beams have depth. A camera with an `orthographic` projection fills one of parallel rays from its plane.
- The grid of a view of 1920 by 1080 pixels takes about 13 megabytes at the quality `high`, and four times as many with cells of half the side. A device whose storage buffers hold less gets larger cells.

A device without compute programs, such as one that runs WebGL2, shows the fog of the formula: the same haze and the same glow of the sun, without the shadows and the lamps in it. The log says so once. The faces of [reflection probes](reflection-probes.md), the captures of the sky and the cells of a [model atlas](model-atlases.md) take that fog on every device.

## Fog and the sky

The fog covers the background that a view clears to, its color, its image or its environment. Along a ray that never ends, an even fog hides everything, and a mist hides the horizon and leaves the sky overhead clear, since a ray that climbs leaves the mist behind. The option `backgroundOpacity` scales what it hides there, and `0` keeps the background as it is.

A view that draws over something else, with a camera that clears only its depth or nothing, puts no fog over what was there. A view with a transparent background over the 2D of an app, or over the camera image of [augmented reality](../xr/augmented-reality.md), wants `backgroundOpacity = 0`, since the fog would otherwise cover the picture behind it.

## Surfaces in the fog

Every surface takes the fog by default: meshes, sprites, texts, lines, points, trails, particles, [volumes of values](volumes.md) and the surfaces of [surface shaders](surfaces.md) and [raw shaders](raw-shaders.md), which write nothing for it. The option `fog` of a material, a sprite, a text, a line, a point cloud, a volume of values or a panel of a GUI takes one out:

```lua
local beacon = graphics3d.newMaterial({model = 'unlit', baseColor = '#FF4030', fog = false})
```

A cloud of [gaussian splats](../lua-api/graphics3d.md#splats3d) takes the fog at the center of each splat, unless the `fog` of its `material` is `false`, such as a capture of a hazy place that already shows its own haze.

A surface whose `toneMapped` is `false` shows its color as it is written, so it takes no fog either.

Transparent surfaces lie in front of an image that already holds its own fog. So a window covers what lies behind it with the fog up to the window alone, a spark that adds light only adds less of it, and a surface that multiplies what lies behind it fades to one that changes nothing. A [transmissive surface](materials.md) takes away the fog in front of it from the light that it lets through and lays it over itself once.

The view of a [mirror or a portal](cameras.md#mirrors-refractors-and-portals) starts at the oblique plane of its camera, the surface that shows its image, and its fog starts there too. The mesh of the mirror then takes the fog in front of it like any other surface, so the fog of the whole way counts once. The [water](surfaces.md#reflections) of a world does the same with what it mirrors and lets through.

The [reflection probes](reflection-probes.md) and the [skies captured from the scene](environment.md#skies-captured-from-the-scene) see the fog of their world. The debug views and the picks see none. A view with [path tracing](path-tracing.md) follows its paths through the clear world and lays the fog over the finished image.

## A fog of one camera

A camera takes a fog of its own in its property `fog`, which wins over the fog of the world. A camera that dives under water turns the sea murky for its own view alone, while the map in the corner keeps the clear air of the world.

```lua
local murk = lighting3d.newFog({color = '#0B3B45', density = 0.25})

local function updateCamera(camera)
    camera.fog = camera.position.y < 0 and murk or nil
end
```

A fog whose `maxOpacity` is 0 keeps one camera clear in a world with a fog.

## Fog in shaders of an app

A surface shader and a raw shader that write their light through the library take the fog without a line of code. A shader that needs the fog at another place, such as a cloud that marches through the air, calls it:

| Function | What it gives |
| --- | --- |
| `vec4 haylen_media_fog(vec3 point)` | The fog and the air between the eye and a point of the world: the light that they scatter and, in its alpha, the share of the light of the point that they let through. |
| `vec4 haylen_media_sky_fog(vec3 direction)` | The fog between the eye and the background in a direction. |

Both come before the exposure of the view, as `s.emission` and the light of a surface do. The [math of a medium](surfaces.md#the-light-inside-a-medium) joins them with a medium of the shader.

## Fog from C++

The C++ type is `lighting3d::Fog3D` of `haylen/3d/lighting/Fog3D.hpp`. Its options are a plain struct, and `Fog3D::create` checks them with the sentences that the [reference](../lua-api/lighting3d.md#errors) lists.

```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"

using haylen::lighting3d::Fog3D;

world.setFog(Fog3D::create({.density = 0.15F, .heightFalloff = 0.4F}));
camera.fog = Fog3D::create({.falloff = Fog3D::Falloff::Linear, .startDistance = 40.0F, .endDistance = 200.0F});
```
