# 🩹 3D decals

This guide explains decals, the pictures that a 3D world projects onto its surfaces: how to place one, what it changes of a surface, which surfaces take it, how decals ride on nodes and how a view draws them. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#decalinstance3d) lists every property.

## Adding a decal

A decal is a picture that a world projects onto the surfaces inside a box, such as a bullet hole, a stain, a poster, a road marking or a puddle, without a mesh of its own. The function `world:addDecal` adds one and returns a `DecalInstance3D`, whose properties read and write the world like those of a light. The box lies around the `position` of the decal and is `size` meters large: its width runs along the `x` axis of its `rotation`, its height along its `y` axis and its depth along its `z` axis. The decal projects along the negative `z` axis, as a camera looks, so a decal without a rotation lands on a wall that faces positive `z`, and one that turns by `-math.pi / 2` around `x` lands on a floor.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local hole = world:addDecal({
    position = m.vec3(0, 1.5, -5),
    size = m.vec3(0.3, 0.3, 0.2),
    baseColorTexture = assets.texture('textures/hole.png'),
    normalTexture = assets.texture('textures/hole-normal.png', {colorSpace = 'linear'}),
})
local puddle = world:addDecal({
    position = m.vec3(2, 0, 0),
    rotation = m.fromAxisAngle(m.right(), -math.pi / 2),
    size = m.vec3(2, 1.4, 0.4),
    baseColorTexture = assets.texture('textures/puddle.png'),
    coversColor = false,
    roughness = 0.05,
})
puddle.visible = false
world:removeDecal(hole)
```

## What a decal changes

A surface takes its decals before its lights, so a decal lies exactly on it, takes its light and its shadows, bends over its shape and never flickers against it. A decal changes these parts of a surface, each by the share that the alpha of its `color` and of its `baseColorTexture` gives:

- The base color, to its `color` times its `baseColorTexture`. It hides the light that the surface gives off by the same share, as a poster over a lamp does. A decal whose `coversColor` is `false` leaves the color and that light of the surface and changes only the rest, as a puddle, a scratch or a dent does.
- The metallic share and the roughness, to its `metallic` and `roughness`. Each one is `nil` unless the decal sets it, and the surface then keeps its own.
- The occlusion, the roughness and the metallic share, to the red, green and blue channels of its `ormTexture`, times its `roughness` and `metallic`.
- The normal, to the one of its `normalTexture`, a normal texture as glTF holds them, bent by its `normalScale`.
- The emission, to which it adds its `emissiveColor` times its `emissiveStrength` and its `emissiveTexture`.

One image may hold many decals, such as a sheet of bullet holes, and the `region` of a decal names its part in shares of the image, so `region = {0.5, 0, 0.5, 0.5}` is the right half of the upper half.

## Where a decal shows

A decal fades out where a surface turns away from it, over `fadeAngle` radians before its `maxAngle`, so a poster on a wall never smears along the side of a door frame. It also fades over the `fadeDistance` meters before its `maxDistance` from the camera, which keeps a floor full of small marks cheap. The `layers` of a decal pick the instances that take it, those whose own `layers` share a bit with them, so the mud on a path never lands on the boots that walk over it. Where decals cross, one with a higher `order` lies over the others, and among decals of one `order` the one added last lies on top.

Every lit surface that is opaque, masked or blended takes decals, also batches, skinned characters, terrains and [surface shaders](surfaces.md). An unlit surface takes none, since it has no light to take them before, and neither does a surface that lets the light behind it through with `transmission`. The [effects of the screen](post-processing.md#effects-of-the-screen) read the normal and the roughness of the surface under a decal, so the reflections of the screen show a puddle by its light alone.

A view draws at most 256 decals, those that cover the most of it, and the [statistics](../tools/developer-tools.md#statistics) count them as `decals3D` and those that it left out as `decalsCut3D`.

## Decals of nodes

A logo on the door of a car or a crack that a scene file places rides on a node through the `decal3d` component. Its properties are the options of a decal, with its textures as package paths, and before each frame draws, the engine places its decal at the node: at the world position and rotation of the node, with its `size` times the world scale of the node. A node that goes off hides its decal, and the decal leaves with its component, its node or its world. The function `graphics3d.setDecal` gives a component a whole decal at once, with textures that code made.

```lua
local tree = nodes3d.tree(scene.world(self))
local door = tree:add({name = 'door', position = m.vec3(0.9, 0.8, 0)})
local logo = door:add({name = 'logo', rotation = m.fromAxisAngle(m.up(), math.pi / 2)})
local decal = logo:addComponent('decal3d', {size = m.vec3(0.4, 0.4, 0.2), baseColorTexture = 'decals/logo.png'})
decal:set('roughness', 0.3)
```

## How a view draws decals

The decals of a world follow its lights through the [clusters of the view](lighting.md#the-lights-that-a-view-takes). A view takes the decals whose spheres its camera sees, at most 256 of them, sorts them by their `order`, and lists each one after the lights of every cluster that its sphere reaches, on the GPU or on the job system as it lists the lights. A lit surface then reads only the decals of its own cluster, which it tests against its point one by one, so a floor under a hundred marks costs a pixel the few marks near it, and a world without decals costs a surface one comparison. A decal adds no draw, reads no depth and works the same on every graphics API, with the samples of the view, in every eye of an XR session and in a render target. Instances of one mesh and one material still share a draw, and only the `layers` of a decal that tell two instances apart split it.

The textures of the decals of a frame and the [cookies](lighting.md#light-cookies) of its lights lie in one texture array, one layer for each texture, since a surface reads the textures of every decal and light around it in one draw. The first view that needs a texture copies it into its layer with its mip levels, whatever its size and format, a smaller one enlarged with its own `filter`, so pixel art keeps its hard edges, and copies it again only when its pixels change, while the texture of a [render target](../lua-api/graphics.md#rendertarget) copies in the frames that draw into it. A layer leaves 120 frames after the last decal or light that used it, or sooner when a new texture finds the array full. The key `decalTextureSize` of the `graphics3d` section of `haylen.json` sets the side of the layers in pixels, 512 by default, a power of 2 from 64 to 2048. Each layer of 512 pixels takes about 1.4 megabytes, and one of 1024 pixels four times that. The array holds up to 255 textures at a time, and a frame whose decals and lights need more fails with a sentence that says to put several pictures in one image and pick them with `region`.

```json
{
    "graphics3d": {
        "decalTextureSize": 1024
    }
}
```

## From C++

The class `graphics3d::RenderWorld3D` holds the decals with `graphics3d::DecalInstance3D` handles. The function `RenderWorld3D::setDecal` replaces the `RenderWorld3D::DecalOptions` of a decal, and `RenderWorld3D::getDecals` gives the array that a renderer of a plugin reads. In C++, `Graphics3DPlugin::getDecalType` names the component type, and `Graphics3DPlugin::setDecal` and `Graphics3DPlugin::getDecal` give a component the `RenderWorld3D::DecalOptions` it shows and read them, with the errors of `RenderWorld3D::addDecal`.

<!-- example
void example(haylen::graphics3d::RenderWorld3D& world)
-->
```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"

haylen::graphics3d::RenderWorld3D::DecalOptions options{.position = {0.0F, 0.0F, 1.0F}, .rotation = haylen::math::Quat::fromAxisAngle(haylen::math::Vec3::right(), -haylen::math::Math::kHalfPi)};
options.color = {.r = 0.3F, .g = 0.1F, .b = 0.1F, .a = 0.8F};
const haylen::graphics3d::DecalInstance3D stain = world.addDecal(options);

options.color.a = 0.4F;
world.setDecal(stain, options);
world.removeDecal(stain);
```
