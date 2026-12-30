# 💡 3D lighting

This guide covers the lights that stand in a 3D world and the shadows that they cast: the types of lights and their physical units, the profiles of real lamps, the lights that ride on nodes, how a view picks the lights that reach what it sees, and how it draws shadows, from the sharp edge at a contact to the soft shadow of a wide lamp, with the light that tinted glass and water let through. The light of the sky around a world, with its ambient light and its reflections, is the subject of the [environment guide](environment.md), and the [materials guide](materials.md#how-surfaces-reflect-light) shows how a surface adds every light up. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#lightinstance3d) lists every property of a light.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world:addLight({type = 'hemisphere', color = m.color('#CFE4FF'), groundColor = m.color('#5A5148'), intensity = 0.8})
world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1), castsShadows = true})
```

## The lights of a world

A light lights every lit surface of its world. The function `world:addLight` adds one and returns a `LightInstance3D`, whose properties read and write the world like those of an instance. Lights use physical units, so the same light looks the same through every camera, and the exposure of the camera decides how bright the image is:

| Type | What it is | Intensity |
| --- | --- | --- |
| `'directional'` | Light from far away along its `direction`, as the sun gives. Its position does not matter. This is the default. | Lux, the light that reaches a surface that faces it. |
| `'point'` | Light from its `position` into every direction, as a bulb gives. | Candela, which fades with the square of the distance and reaches 0 at its `range`. |
| `'spot'` | Light from its `position` into a cone around its `direction`, as a flashlight gives. The cone is full up to its `innerConeAngle` and fades to nothing at its `outerConeAngle`, both in radians from its direction. | Candela, as a point light. |
| `'ambient'` | The same light on every surface from every side, which surfaces scatter and reflect as a sky of its color. | Lux. |
| `'hemisphere'` | The light of the sky on the surfaces that face against its `direction` and the light of the ground, `groundColor`, on those that face along it, blended between them, which smooth surfaces mirror by the side their reflection points to. | Lux. |
| `'rectangle'` | Light from every point of one side of a rectangle of its `size` in meters around its `position`, facing its `direction`, with its width along its `widthAxis`, as a window, a light panel or a screen gives. Highlights take the shape of the rectangle, and its light reaches 0 at its `range` from its position. It casts no shadows. | Nits, the luminance of its lit side. |
| `'disk'` | Light from every point of one side of a round panel, as a rectangle light gives, whose `size` holds the diameters along its width and its height, so a disk of two different diameters is an ellipse. | Nits, as a rectangle light. |

The `direction` of a light is where its light travels, so a sun high in the sky points down, and the default direction is straight down. A world keeps the direction at a length of 1. The colors of a light are sRGB, like every color of an app.

```lua
local lamp = world:addLight({type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 20, position = m.vec3(0, 2, 0), range = 6})
local sky = world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8})
lamp.position = m.vec3(1, 2, 0)
lamp.visible = false
world:removeLight(sky)
```

At an exposure of 1, the default of a camera, a directional light of pi lux, about 3.14, lights a white surface that faces it to about white. A camera with a physical lens and settings exposes the light of the real world instead: the sun gives about 100,000 lux, a room about 300 lux and a bulb of 100 watts about 130 candela.

A rectangle or disk light lights a surface as the reflection of the surface gathers the light of the whole area, its soft diffuse light and highlights that stretch with the shape of the area, through a table of linearly transformed cosines: a cosine turned and stretched by a matrix to match the reflection of each roughness at each angle of the view, whose integral over a rectangle or an ellipse has a closed form, so a surface pays one lookup of the table and the corners or the axes of the area, not one sample for each point of it. The module `haylen_art.ltc_tables` of the tooling fits the table for the reflection of the mesh program and writes `engine/data/ltc-ggx.bin`, which the engine embeds. The `widthAxis` turns to cross the `direction` at a length of 1. A rectangle or disk light that asks to cast shadows raises an error, such as `A rectangle light casts no shadows, so it cannot ask to cast them.`

```lua
local panel = world:addLight({type = 'rectangle', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 40, position = m.vec3(0, 2.8, 0), direction = m.vec3(0, -1, 0), size = m.vec2(1.2, 0.6), widthAxis = m.vec3(1, 0, 0), range = 12})
local lamp = world:addLight({type = 'disk', intensity = 1500, intensityUnit = 'lumens', temperature = 3000, position = m.vec3(3, 2.8, 0), size = m.vec2(0.4, 0.4), range = 12})
```

A directional light is also a body of the sky. The background of a gradient or an atmosphere shows it as the sun or the moon, it lights the sky of an atmosphere with its clouds, and the shader of a sky reads its direction and its light. Its `skyBody` picks which: `'sun'`, `'moon'`, `'none'`, or `'auto'`, the default, which makes the brightest light the sun when no light names itself so. A [time of day](environment.md#the-time-of-day) turns both lights by the hour. The [environment guide](environment.md#the-sun-and-the-moon) explains it.

```lua
local moon = world:addLight({type = 'directional', color = '#B8C8FF', intensity = 0.2, direction = m.vec3(-0.4, -0.7, 0.2), skyBody = 'moon'})
```

The ambient and hemisphere lights reach every surface, so they fill the sides that the other lights miss, as the light that bounces around a real place does. [The lights that a view takes](#the-lights-that-a-view-takes) explains which lights each view takes.

### Lumens and temperature

The box of a real bulb gives its light in lumens and its color in kelvin, so a light takes both. A point, spot, rectangle or disk light whose `intensityUnit` is `'lumens'` reads its `intensity` as the light that it sends out in all, and works out the rest: a point light spreads it over every direction, or over the shares of its [profile](#light-profiles), a spot light over its cone, so a narrower cone is brighter, and a rectangle or disk light over its area and the half of space that it faces, so a larger panel is dimmer. The property `standardIntensity` tells the candela or the nits that it comes to. A bulb of 60 watts gives about 800 lumens and a tube of an office about 3000.

The `temperature` tints the color of the light as a glowing body of that many kelvin beside the white of 6500, the default, which changes nothing. Lower is warmer and higher is bluer: a candle glows at about 1900 kelvin, a warm bulb at 2700, a studio lamp at 3200, the sun at noon at 5500 and a clear sky past 10000. The tint keeps the luminance, so a warmer lamp stays as bright, and it multiplies the `color`, so a colored gel in front of a warm lamp takes both.

```lua
local bulb = world:addLight({type = 'point', intensity = 800, intensityUnit = 'lumens', temperature = 2700, position = m.vec3(0, 2.2, 0)})
print(bulb.standardIntensity) -- About 64 candela.
```

### Lights that take light away

A light with an `intensity` below 0 takes light away from the surfaces that it reaches, with the same shape, distance and layers as a light that gives it. It darkens what a scene cannot shade by itself, such as the back of a cave under a bright sky, the corner of a room or the ground under a character without a shadow. The surface never goes darker than black, whatever the lights take from it. Such a light shows no lens flare and no light shafts, and the export of a [model](models.md) leaves it out.

```lua
local gloom = world:addLight({type = 'point', intensity = -6, position = m.vec3(0, 1, -8), range = 5})
```

### Lights of some layers

A light lights only the instances that share a layer with it. Both have a `layers` of 32 bits, every one by default, so a lamp of a stage can light the actors and leave the scenery alone, and a light that follows the hero can make the hero stand out from the room. Only the light follows the layers: the shadows of the light still come from every instance that casts them.

```lua
local heroes = 1 << 4
hero.layers = 1 | heroes
world:addLight({type = 'spot', intensity = 60, position = m.vec3(0, 4, 3), direction = m.vec3(0, -4, -3), layers = heroes})
```

### Highlights of a light

The `specular` of a light scales the highlights and reflections that it gives and leaves its diffuse light as it is. A fill light with a `specular` of 0 brightens the dark side of a face without a second bright spot in the eyes. The size of the source also shapes a highlight: a `sourceRadius` of a point or spot light, and a `sourceAngle` of a directional light, widen the highlight of a smooth surface as a larger bulb does, while the highlight of a rough surface is wider than the bulb already and keeps its shape.

### Light in the fog

A [volumetric fog](fog.md#shafts-shadows-and-lamps-in-the-fog) shows the light itself on its way through the air, as the beam of a torch in a cellar. The `fogIntensity` of a light scales that beam and leaves the light on the surfaces as it is: `0` keeps a fill light out of the fog, and `3` makes the beam of a lighthouse stand out.

### Lights that fade with distance

A lamp far from the camera costs work and changes little. A point, spot, rectangle or disk light with a `maxDistance` shines no more once its position lies that many meters from the camera, and fades over the last `fadeDistance` meters before it, so a street of lamps goes dark in the distance without a pop.

```lua
for index = 1, 200 do
    world:addLight({type = 'point', intensity = 30, position = m.vec3(index * 12, 5, 0), maxDistance = 150, fadeDistance = 30})
end
```

## Light profiles

A real lamp sends its light unevenly: a desk lamp throws a bright circle down and leaves the ceiling dark, and a wall washer spreads a fan of light along the wall. The makers of lamps measure this and publish it as an IES file of LM-63, a text file with the candela of the lamp along a grid of directions. A point light shines by such a profile through its `profile`, a [`LightProfile3D`](../lua-api/lighting3d.md#lightprofile3d), so the light of a scene looks like the lamps that the scene shows. The `intensity` of the light is then the one of its brightest direction, which the `peakIntensity` of the profile gives for the lamp as it was measured, and every other direction takes its share of it. The vertical angles of the profile run from the `direction` of the light, and its horizontal angles run around the direction from its `widthAxis`, so a profile that is not round turns with the light.

The engine reads the files of LM-63-1995, LM-63-2002 and LM-63-2019 with the photometry of type C, the one of almost every lamp of a building, and of type B, the one of floodlights, and refuses the photometry of type A, which cars use, with a sentence that says to export the file with type C. It samples every file on one grid of 64 vertical and 16 horizontal angles, normalized to the brightest direction, and the light of a surface blends the four nearest directions of the grid, so a profile costs one lookup for each light of a surface. The lights of one world shine by at most 8 different profiles, and any number of lights may share one. An IES file of the package loads as the asset `lightProfile3d`, which the `light3d` component of a node takes by its path, `lighting3d.newLightProfile` reads the text of a file that the app downloaded, and `lighting3d.newLightProfileFromSamples` takes the numbers of a measurement in another format.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')

local profile = assets.load('lamps/desk.ies')
local lamp = world:addLight({type = 'point', intensity = profile.peakIntensity, position = m.vec3(0, 2.2, 0), direction = m.vec3(0, -1, 0), range = 12, profile = profile})
local hall = tree:add({name = 'hall lamp', position = m.vec3(4, 3, 0), rotation = m.fromEuler(m.vec3(-math.pi / 2, 0, 0))})
hall:addComponent('light3d', {type = 'point', intensity = 900, range = 15, profile = 'lamps/wall-washer.ies'})
```

A glTF file of `EXT_lights_ies` places profiled lights on its nodes, which a [model](models.md#cameras-and-lights-of-a-file) turns into lights of its nodes.

## Light cookies

A window throws its frame onto the floor, the leaves of a tree break the light of the sun and a projector paints a picture on a wall. A light does the same with a `cookie`, a picture that it shines through, as through a slide: the light takes the color of the picture in each direction, so white lets all of it through, black holds it back and a color tints it. A directional, point or spot light takes one, and another type raises `Only a directional, point or spot light shines through a cookie.`

The picture lies upright as the light sees it, with its right side toward the `widthAxis`, and each type of light spreads it in its own way. A spot light fits the whole picture into its outer cone. A point light wraps it around itself as a panorama twice as wide as it is high, with the bottom edge along its `direction` and the middle toward its `widthAxis`, so the holes of a lantern shine all around it. A directional light repeats it in tiles of its `size` in meters, one of them around its `position`, so a picture of clouds drifts over a field as the position moves.

```lua
local assets = require('haylen.assets')

world:addLight({type = 'spot', intensity = 900, position = m.vec3(0, 3, 4), direction = m.vec3(0, -1, -2), outerConeAngle = 0.5, range = 20, castsShadows = true, cookie = assets.load('light/window.png')})

local clouds = world:addLight({type = 'directional', intensity = 4, direction = m.vec3(0.3, -1, 0.2), size = m.vec2(60, 60), cookie = assets.load('light/clouds.png')})
function Scene:update(dt)
    clouds.position = clouds.position + m.vec3(2 * dt, 0, 0)
end
```

The cookies of a frame lie in the texture array of the [decals](decals.md#how-a-view-draws-decals), so they share its 255 textures and the side of its layers, the key `decalTextureSize`, and the texture of a [render target](../lua-api/graphics.md#rendertarget) plays a moving picture. A cookie works together with the shadows, the profile and the layers of its light. Transmissive surfaces take the light without its cookie, since the copy of the view that they refract takes the place of the array, and the lens flares and the light shafts of a light show its color alone.

## Lights of nodes

A lamp on a cart, a torch in a hand or the headlights of a car ride on their nodes through the `light3d` component, so no code moves a light each frame. The component holds the options of a light as its properties, such as its `type`, `color`, `intensity` and `range`, and before each frame draws, the engine places its light in the render world of the tree at the node: at the world position of the node, shining along the negative z axis of the node, the way a spot light of a glTF file points. The render world keeps the version of a light that holds still, so a still lamp costs no work. A node that goes off turns its light dark, and the light leaves with its component, its node or its world. A model places every light of the `KHR_lights_punctual` and `EXT_lights_ies` extensions of its file this way, as the [models guide](models.md#cameras-and-lights-of-a-file) explains.

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

local tree = nodes3d.tree(scene.world(self))
local cart = tree:add({name = 'cart', position = m.vec3(-4, 0, 0)})
local lantern = cart:add({name = 'lantern', position = m.vec3(0, 1.5, 0)})
lantern:addComponent('light3d', {type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 30, range = 6})
tween.to(cart, 3, {x = 4})
```

In C++, `Graphics3DPlugin::getLightType` names the component type, and `Graphics3DPlugin::setLight` and `Graphics3DPlugin::getLight` give a component the `lighting3d::Light3D` it shines with and read them, with the errors of `RenderWorld3D::addLight`.

## Lights that cast shadows

A directional, spot or point light casts shadows when its `castsShadows` is `true`. Every instance casts a shadow unless its own `castsShadows` is `false`, which suits a particle or an object of the user interface, and shadows fall on every instance unless its `receivesShadows` is `false`, as [Shadow casting](#shadow-casting) explains. Blended and transmissive surfaces cast lighter shadows tinted by what they let through, as [Shadows of transparent surfaces](#shadows-of-transparent-surfaces) explains. The `shadowIntensity` of a light softens all of its shadows, the `shadowFaces` of a material picks the faces that cast, and an instance with `shadowOnly` casts its shadow without drawing, as [Shadow casting](#shadow-casting) explains. A light whose `shadowMethod` is `'volume'` casts the shadows of the meshes made with `shadowVolume`, and one whose method is `'planar'` flattens every caster onto its `shadowPlane`, such as a floor, as [Planar shadows](#planar-shadows) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1), castsShadows = true})
local torch = world:addLight({type = 'spot', intensity = 200, position = m.vec3(0, 3, 0), range = 12, outerConeAngle = 0.5, castsShadows = true})
local window = world:add({mesh = pane, materials = {glass}, castsShadows = false})
```

A few words of this page name the parts of shadows:

- A shadow map is an image that the light draws of the scene. Each texel holds how far the light shines there until it meets something, so a surface behind that distance lies in shadow.
- The shadow atlas is the one large image that holds the shadow maps of all lights.
- A cascade is one of the shadow maps of a directional light. The first one covers the near part of the view, and the next ones cover larger parts farther away.
- The penumbra is the soft edge of a shadow, where a surface sees a part of the light. A larger light and a caster farther away make it wider.
- The moments of a shadow map are the mean depth of a small area and how much the depth varies there. The filters `'vsm'` and `'evsm'` blur them instead of the shadow.

A light that casts shadows takes these options:

| Option | Default | What it does |
| --- | --- | --- |
| `shadowMethod` | `'map'` | How the light casts: `'map'` through the shadow atlas with the filters below, `'volume'` through stencil volumes for hard shadows exact to the pixel, or `'planar'` flattened onto `shadowPlane`, the cheapest. [Shadow volumes](#shadow-volumes) compares them. |
| `shadowPlane` | the plane `y = 0` | The plane that planar shadows fall on, with its front side toward the light. |
| `shadowMapSize` | the [quality](rendering.md#quality), 1024 without one | The texels on a side of the shadow maps of the light, 256, 512, 1024 or 2048: each cascade of a directional light, and the most that a spot light takes, while a face of a point light takes at most half of them. More texels draw sharper shadows and take four times the memory and the pixels for each step. |
| `shadowCascades` | the [quality](rendering.md#quality), 4 without one | The cascades of a directional light, from 1 to 4. Each cascade covers a part of the view, the nearest ones in more detail, so more cascades keep near shadows sharp up to a long distance. |
| `shadowDistance` | the quality, 50 without one | The distance from the camera in meters where the shadows of a directional light fade out. A shorter distance gives sharper shadows. |
| `shadowCascadeSplit` | `0.75` | How the cascades share the shadow distance, from 0 for parts of the same length to 1 for parts that each grow by the same factor, which keep the most detail near the camera. |
| `shadowCascadeBlend` | `0.1` | The last share of each cascade that blends into the next one, from 0 for none to 1 for the whole cascade. A larger share hides the change of detail and reads two cascades in more of the view. |
| `shadowDistanceFade` | `0.1` | The last share of the shadow distance over which the shadows of a directional light fade out, from 0 for a hard end to 1. |
| `shadowBias` | `1` | How far each point moves toward the light before it looks up its shadow, in texels of the shadow map. |
| `shadowNormalBias` | `1` | How far each point moves along the normal of its surface before it looks up its shadow, as a share of the reach of the filter of the shadows, which grows as the surface turns away from the light. |
| `shadowFilter` | the quality, `'pcf'` without one | How the edges of the shadows soften: `'pcf'` for an even edge a few texels wide, `'pcss'` for an edge that softens away from the caster as a light of a real size casts it, and `'vsm'` or `'evsm'` for an even soft edge as wide as `shadowBlur`. [Shadow filters](#shadow-filters) compares them. |
| `sourceRadius` | `0.05` | The radius in meters of the source of a spot or point light, which widens the penumbra of `'pcss'` and the highlight of a smooth surface. |
| `sourceAngle` | `0.0093` | The angle in radians that the source of a directional light covers in the sky, the size of the sun by default, which widens the penumbra of `'pcss'`, up to 0.5. |
| `shadowBlur` | `2` | The radius in texels of the blur of the moments of `'vsm'` and `'evsm'`, from 0 to 8. |
| `shadowLeakReduction` | `1` | How strongly `'vsm'` and `'evsm'` cut the light that leaks into a shadow where casters stand over each other, from 0 to 3. [Shadow filters](#shadow-filters) explains it. |
| `shadowIntensity` | `1` | How much light the shadows hold back, from 0 for none to 1 for all the light that a caster blocks. |

A light that leaves `shadowMapSize`, `shadowCascades`, `shadowDistance` and `shadowFilter` out takes them from the [quality](rendering.md#quality) of the renderer, so one setting of the app changes every such light. A light that sets one keeps it at every quality, and `nil` gives it back to the quality.

The biases keep a surface from shadowing itself, which shows as stripes or dots, called shadow acne. Raise them when acne shows, and lower them when shadows start a little away from the objects that cast them. A spot light that casts shadows keeps its `outerConeAngle` below a right angle, since one shadow map covers its cone. [How a view draws shadows](#how-a-view-draws-shadows) explains how views draw shadows.

A directional, spot or point light whose `contactShadows` is `true` also takes the contact shadows of the views whose cameras name the effect `contactShadows`: the short shadows where surfaces meet, which the texels of a shadow map are too coarse for, for the first three such lights of a view, as the [post-processing guide](post-processing.md#contact-shadows) explains.

```lua
local lamp = world:addLight({type = 'point', intensity = 60, position = m.vec3(0, 1.5, 0), range = 6, contactShadows = true})
```

A directional, spot or point light whose `lensFlare` is `true` shows the flare of a lens in the views whose cameras name the effect `lensFlares`, as the [post-processing guide](post-processing.md#lens-flares) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -0.4, -1), lensFlare = true})
```

A directional, spot or point light whose `lightShafts` is `true` casts the rays of light through a hazy air in the views whose cameras name the effect `lightShafts`, as the [post-processing guide](post-processing.md#light-shafts) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.2, -0.15, 1), lightShafts = true})
```

## The lights that a view takes

A view lights its surfaces with the lights of its world that can reach what it sees, at most the light budget, the key `lights` of the `graphics3d` section of `haylen.json`, from 1 to 2048 and 1024 by default, which [`graphics3d.maxViewLights`](../lua-api/graphics3d.md#graphics3dmaxviewlights) returns, or fewer where the `lights` of the [quality](rendering.md#quality) say so. It skips the lights whose `visible` is `false`, the point, spot, rectangle and disk lights past their `maxDistance`, and those whose range, a sphere around their position, lies outside the frustum of its camera, since they cannot light anything it shows. When more lights remain than a view takes, it keeps the directional, ambient and hemisphere lights first, then the point, spot, rectangle and disk lights that shine strongest at the camera, by their intensity, times the area of a rectangle or disk, over the square of their distance from it, and cuts the rest. The [statistics](../tools/developer-tools.md#statistics) count the lights that the views of a frame took as `lights3D` and those they cut as `lightsCut3D`, so a scene that loses lights shows it.

A surface does not loop over every light of its view. The view splits what its camera sees into clusters, 16 tiles across its image by 9 down by 24 slices of depth that grow with the distance from the camera, and lists in each cluster the point, spot, rectangle and disk lights whose spheres of light reach it. On the [modern tier](post-processing.md#tiers) of a device with compute, the job system finds the box of clusters that the sphere of each light reaches with the rest of the work of the view, and three dispatches of the compute programs of the shader package `clusters3d` list the lights of each cluster on the GPU before the passes of the frame: one counts the lights of each cluster, one places the list of each cluster after the one before it, and one writes each list. So only the boxes of the lights travel to the GPU, and the frame thread never walks the clusters. A device without compute lists them on the job system instead, and both list the same lights of each cluster in the same order. A surface then reads the directional, ambient and hemisphere lights and only the lights of its own cluster, so a hundred small lamps over a street cost each pixel the few lamps near it. The clusters reach as far as the farthest light reaches along the camera, and a surface beyond them takes no point or spot light. Each light takes 64 bytes, and 64 more when it has a cookie, a shadow mask, `layers` of its own or a `specular` or `fogIntensity` other than 1. Each cluster lists its lights in 16 bits each. On the [modern tier](post-processing.md#tiers) the lights and the lists lie in [storage buffers](../graphics/rhi.md#storage-buffers), and on the portable tier, WebGL2 and OpenGL ES 3.0 among them, in one data image of floats that the surfaces read texel by texel, the table of [rectangle lights](#the-lights-of-a-world) in its first 8 rows, the samples of the [light profiles](#light-profiles) of the world in the next 2 rows, the lights with the decals and the probes of the view in the next 19 rows and the lists under them, two words of 32 bits to a texel as four halves of 16 bits. The table lies in a storage buffer of its own on the modern tier, and the samples of the profiles lie before the lights in their storage buffer, written only in a frame where the profiles of the world changed. So the lights, their lists and the table take one texture unit of a surface on the portable tier and none on the modern tier, which leaves the units for the shadows and the maps of materials. The [transmittance map](#shadows-of-transparent-surfaces) and the moments of the variance filters lie in two layers of one image over the shadow atlas, so they take one unit together. The largest lit surface, a transmissive one with every texture of its material, shadows with both soft filters, the light of the screen and the reflection cube of an [environment](environment.md), reads 15 textures on the portable tier, and 16 with the texture array of the [layers of its material](materials.md#layers-of-materials), within the 16 texture units that WebGL2 promises. A view whose 2048 lights each reach every cluster still lists them in 3463 rows of 1024 words in a storage buffer and in 1761 rows of the data image, within the 2048 rows that every device holds. A view writes its lights and its lists only in a frame where its camera or its lights changed, and only the lights it took, so a still view sends them only once.

The GPU test `GpuRenderer3DTest.LightsEveryPixelWithTheLampsOfAGridThroughItsClusters` lights a floor with 256 lamps on the points of a grid of 10 by 10 by 10 and checks that every pixel takes the light of every lamp that reaches it, on every graphics API, and `GpuRenderer3DTest.ListsTheLightsOfClustersOnTheGpuAsTheCpuDoes` checks that the compute programs list the words of the CPU to the bit on every graphics API with compute. The row `lights-1000 turning` of the render benchmark lists the clusters again in every frame, and the rows of the light clusters of the `algorithm` benchmark show the work that compute takes off the CPU. The row `lights-1000` of the [render benchmark](../tools/benchmarks.md) draws 768 boxes under 1000 lamps that the view takes all of. On Mesa lavapipe, the Vulkan rasterizer of the CPU, on a shared Linux machine of 16 cores, a frame of that row took from 143 to 224 ms of GPU time with all 1000 lamps, while the same boxes under the sun alone took from 50 to 93 ms, as the load of the machine changed between the runs.

## How a view draws shadows

A view draws the shadows of its lights that cast them into tiles of one shadow atlas, a depth image four shadow maps wide and two high. Its shadow maps take the `shadows.mapSize` of the [quality](rendering.md#quality), 1024 texels on a side without one, so the atlas takes 4096 by 2048 texels, and 8192 by 4096 for maps of 2048 texels, which is 128 MB at 32 bits for each texel. A light whose `shadowMapSize` asks for more makes the atlas grow, which shrinks again once the quality changes. A device whose images are smaller than the atlas halves the maps until it fits. Each tile holds the depth of the casters as a light sees them, and a lit surface compares its own depth with it to know whether the light reaches it. The atlas and the images beside it go once no view cast a shadow for four seconds at 60 frames per second, so an app that leaves a scene of 3D gets their memory back, and the next view that casts shadows makes them again.

- The first directional light of a view that casts shadows takes its cascades in the left half of the atlas, each a tile of one whole shadow map, or of the `shadowMapSize` of the light where it names a smaller one. The cascades split the view from its near plane to the shadow distance of the light, the near ones short and the far ones long, so the shadows close to the camera keep their detail. Each cascade covers its part of the view only where what the view holds lies: inside the square of the sphere around that part, whose size stays the same as the camera turns, each side of the cascade shrinks to the rectangle where the part of the view meets the boxes of the instances that the camera sees, in whole steps of the fourth root of 2, and the rectangle moves by whole texels, so the edges of the shadows hold still while the camera moves. A cascade over a town under a low sun, whose part of the view reaches far above the roofs, then spends its texels on the town, so the long shadows of a low sun keep their detail. The depth of a cascade still reaches back to every caster between the light and its part of the view, wherever it stands. Bounds with a radius of a thousand kilometers or more, as those of particles that nothing holds, tell nothing about where an instance is, so they change neither the size nor the depth of a cascade, and such an instance casts from the depth that the others give it. The `shadowCascadeSplit` of the light picks how much longer the far cascades are than the near ones. The last tenth of each cascade blends into the next one, which covers that part of the view too, and the last tenth of the shadow distance fades to full light, and `shadowCascadeBlend` and `shadowDistanceFade` change both shares. The texels turn with the light by the shortest way from straight down, so a sun that moves, also right overhead, slides them under a shadow no faster than it moves itself.
- Each spot light that casts shadows takes a square tile in the right half of the atlas through a perspective as wide as its cone, and each point light takes six of them, the faces of a cube around it, each a perspective of a right angle. The side of a tile follows how much of the screen the light covers: the diameter in pixels of the sphere that its light reaches, as the view sees it, rounded up to a power of 2, from a sixteenth of a shadow map, and 32 texels at least, up to the whole shadow map of the light for a spot light and half of it for a face of a point light. With maps of 1024 texels, that is from 64 up to 1024 and 512 texels. A light whose sphere holds the camera takes the largest tile. A tile keeps its side until the light covers 15 percent more than it or less than half of it, so a light that moves a little never resizes its tile. While the tiles cover more than the right half, the largest of them halves, so the lights that the views see largest give up texels first. A view shadows up to 128 tiles, such as 100 spot lights, or 21 point lights and 2 spot lights.

Other lights that ask for shadows, such as a second directional light or a light past the last free tile, light the view without them. A surface first takes four comparisons of depths of the GPU, each the blend of the comparisons of four texels, weighted into a narrow tent around its point, and reads four depths of the tile farther out. A point where they all find light takes all the light at once, and one where they all find a caster takes none. Otherwise the four depths nearest to the point join the search, and the mean distance of the casters that it found from the point and the size of the source of the light give the penumbra by similar triangles, so a shadow is sharp where its caster meets the surface and softens away from it, as a real light casts it. At the contact the surface keeps the narrow tent, whose contrast rises until the edge is about 1.4 texels wide. As the penumbra widens, that edge blends into nine comparisons weighted into a tent five texels wide. Neither shows the steps of the texels, so a slanted edge runs smoothly and a caster as thin as a texel, such as a rope, throws one thin line. A light whose source has no size casts the sharp edge at any distance. The atlas takes a depth format whose comparisons the device blends, which every graphics API of the engine has. Before it looks, each point moves toward the light by the `shadowBias` of the light, in texels, and each lookup compares the depth that the plane of the surface has at its own place in the tile, from the slope of that plane as the light sees it, so a surface at any angle to the light never shadows itself inside the tent. The lookups also move along the normal of the surface by half a texel times the `shadowNormalBias`, which grows with the sine of the angle between the surface and the light, for a curved surface that leaves its plane inside the tent, while the depth they compare stays where the point is. So a shadow keeps the length that its caster gives it, even under a sun a few degrees above the horizon, and a surface that faces the light keeps its shadows right at the objects that cast them. A spot or point light measures its texels at the distance of each point, so its tiles take the same filter and biases in their own texels.

The atlas keeps the tile of each spot and point light from frame to frame and draws it again only when what it shows changes: a caster in it that moves, appears, leaves, changes its mesh or what its shadow shows of its material or stops casting, a light that moves, turns, changes its cone, its range, its filter or its blur, or a tile that takes another side or another place. A caster whose cutout comes from a [render target](../lua-api/graphics.md#rendertarget) draws its shadow again in the frame after each one that draws into the target. A change that the tile does not show, such as the color or the intensity of the light, draws nothing, and no timer ever draws a tile again. Every view of a world shares the tiles of its lights, at the side that the view that sees the light largest asks for. So a hundred spot lights over a still scene cost their tiles once, and a frame then draws only the tiles of the lights whose casters move. The cascades of the sun follow the camera, so they draw in every frame.

The cascades of a directional light follow the camera, so each view draws them in every frame, and they fill most of the atlas. A view leaves them out while nobody would see them: while the `intensity` or the `shadowIntensity` of the light is 0, while its color is black and while nothing in reach casts a shadow. So a sun that sets costs no shadow maps at night.

The frame thread draws the tiles that changed in one pass before the first view, clearing each tile before its casters draw, and the cascades of each view in one pass right before the view, so every view reuses one atlas. The views choose their tiles and their casters on the job system with the rest of their work, and the [statistics](../tools/developer-tools.md#statistics) count the tiles that a frame drew as `shadowTiles3D` and the tiles that the atlas kept without a draw as `shadowTilesCached3D`. A device that samples no depth image draws its views without shadows and says so once in the log.

### Shadow filters

Each light picks the filter of its shadows in `shadowFilter`, or leaves it to the [quality](rendering.md#quality), and each filter is a variant of the programs of the views, so a view pays only for the filters of the lights it takes. The shadow maps of point and spot lights are one too, which an app that lists its features keeps with `lampShadows`. The soft filters need the `softShadows` feature of `graphics3d.features`.

| Filter | What it draws | What it costs |
| --- | --- | --- |
| `pcf` | The percentage-closer filter above: an edge about 1.4 texels wide where the caster meets the surface, which widens with the size of the source of the light to the tent of nine blended comparisons, a few texels of its tile, away from the caster. | Four comparisons and four depths for each point, four more depths near the edge of a shadow and the nine comparisons of the wide tent only in its penumbra. The default. |
| `pcss` | Percentage-closer soft shadows: an edge that starts sharp where the caster meets the surface, as with `pcf`, and keeps softening past the tent as the surface gets farther from the caster, as wide as a light of a large size casts it, smooth at every size without the help of temporal antialiasing. | A pyramid of the depths of each tile that draws, four small passes for all the tiles of a frame together. Then for each point about 15 lookups inside a full shadow, about 25 in full light, about 30 in a narrow penumbra and about 65 in a wide one. |
| `vsm` | Variance shadow maps: the tile keeps the mean and the mean square of the depths, blurred by `shadowBlur` texels, and a surface takes the light that the bound of Chebyshev gives for its depth, an even soft edge of any width. | Four lookups for each point, which the shader blends, and two passes of blur for each tile that draws. |
| `evsm` | Exponential variance shadow maps: the moments of depths warped by an exponential up and down, which let less light leak where casters stand over each other than `vsm` does. | One blended lookup for each point, and the two passes of blur of `vsm`. |

The size of the source of the light sets the penumbra of `pcf` and `pcss`: `sourceRadius` in meters for spot and point lights, 0.05 by default, and `sourceAngle` in radians for a directional light, 0.0093 by default, the size of the sun in the sky. A size of 0 casts hard shadows. The variance filters keep their moments in an image of half floats that lies over the atlas and takes 2048 by 1024 texels at any size of the shadow maps, 1024 by 512 on a device whose images are smaller than 4096 texels, which they draw into and blend between texels. The `vsm` filter keeps each of its two moments in two half floats, the half float nearest to it and what that half float misses, since its variance is the small difference of two close moments, which one half float would lose over the depth of a cascade. The shader blends the four texels around a point itself, since many GPUs round what their samplers blend to half floats, which would lose that difference again and tear the edges of the shadows. The `evsm` filter warps its depths into moments far apart, which half floats hold as they are. A device that draws into no image of half floats that it also filters draws the lights of `pcss`, `vsm` and `evsm` with `pcf` and says so once in the log.

The `pcss` filter keeps a pyramid of the depths of a tile, at the place of the tile in that same image. Each block of the pyramid holds its nearest and its farthest depth and how the depths between them spread, and the blocks of each of its five levels are twice as large as those of the level before. A wide penumbra reads a few large blocks in place of many single texels, each by the part of it that the source covers, so it shows neither grain nor steps, however wide it is. At the default size of the shadow maps the widest penumbra reaches 128 texels to each side of the edge, and less in the small tile of a light that covers little of the screen. A contact reads the shadow map itself, as `pcf` does, so it stays sharp. The filter takes the mean distance of the casters around a point, so where casters stand at very different distances, such as leaves high over a table and close to it, their shadows share one softness between them. On a surface that the light meets at a few degrees, the penumbra stays narrower than the source throws it, and the surface never shadows itself. A sun with `pcss` gives each cascade square texels, so its penumbra is as wide along every direction.

The first light of a view with soft shadows or a variance filter makes the image of the moments and the transmittance map under it, 32 MB together at the default size, and the first one with `pcss` also the two images that its pyramids build in, 8 MB. They stay from then on.

The variance filters cannot tell a caster that nearly touches a surface from the surface itself. Under a sun with one cascade of 50 meters, `vsm` lets light through under a caster closer than about 25 centimeters, so a shadow fades where its caster meets the floor. More cascades or a shorter `shadowDistance` bring that distance down, and `pcf` and `pcss` keep the contact dark.

Where one caster stands over another, such as a balcony over a table, the moments of a texel mix two far depths, and the bound of the variance filters lets a thin light through the shadow of the lower one. Both filters take away the share of light below a threshold, 0.25 for `vsm` and 0.05 for `evsm`, and spread the rest over the whole range. The `shadowLeakReduction` of the light multiplies that threshold: raise it where a leak still shows, up to 3, and lower it where the soft edges look too dark, down to 0, which keeps every edge as wide as the blur makes it.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
world:addLight({type = 'spot', intensity = 40, range = 8, position = m.vec3(0, 3.5, 0), castsShadows = true, shadowFilter = 'pcss', sourceRadius = 0.1})
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true, shadowFilter = 'vsm', shadowBlur = 3})
```

### Shadows of transparent surfaces

Glass, water, a window of colored glass and smoke let some of the light through, so their shadows are lighter than the shadow of a wall and take their color. The atlas has a transmittance map next to it, an image of half floats of 2048 by 1024 texels at any size of the shadow maps, half the size of an atlas of maps of 1024 texels, with the same tiles, which holds for every texel the share of each color of the light that the transparent casters in front of it let through and the depth of the nearest of them. A blended surface lets through the share of the light that its alpha leaves uncovered, and a lit surface with `transmission` above 0 lets through its transmission tinted by its base color, both with the base color texture, the maps and the vertex colors of the surface at each point, less what its metallic share and its reflection at a head-on view keep back, and dimmed by its `attenuationColor` over its `thickness` when its refraction is not `'thin'`. A transmissive surface that a mask or hashed alpha cuts lets the whole light through its holes. So a red glass casts a red shadow, a window of stained glass the colors of its texture, a clear glass a pale one, smoke a soft gray one and a window of half alpha half a shadow. The casters of a tile multiply what they let through, so two panes of glass let through less than one, and their order does not matter.

Opaque, masked and hashed surfaces still cast their depth into the atlas, which no light passes, and a transparent surface casts nothing there, so a lit surface takes the light that the atlas gives it and then the share of the transmittance map, but only where the surface lies behind the transparent casters, so the glass never tints itself or what stands in front of it. Each tile of a light draws the map only when transparent casters stand in it, and a tile without them reads nothing more. The shadows of opaque casters keep the filter of their light, and the map gives the edges of transparent casters a blend of four of its texels. A material with `overlay` casts nothing. A device that draws into no image of half floats that it also blends casts the shadows of transmissive surfaces as opaque ones and those of blended surfaces not at all, and says so once in the log.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true})
local redGlass = graphics3d.newMaterial({baseColor = {r = 1, g = 0.2, b = 0.2, a = 1}, transmission = 1, roughness = 0.05})
local smoke = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.5, g = 0.5, b = 0.5, a = 0.4}, alphaMode = 'blend'})
```

### Caustics

A glass ball, a lens or a bottle of water bends the light that crosses it, so the light gathers into bright lines and spots on the table behind it. These bright patterns are caustics. A material with `caustics` set to `true` focuses the light that it lets through this way, on the modern tier of the [tiers](post-processing.md#tiers). When its transparent casters draw the transmittance map, each pixel bends the ray of the light into the volume by the `ior` of the material at the normal of the surface, carries the narrow beam that the pixel takes to the depth that the atlas keeps behind it, and compares the size of that beam with the size of the straight one. Where the bent rays meet, the beam narrows and the share of light in the map rises above 1, so the shadow of the glass turns brighter than the light around it. Where the rays part, the share falls. A beam focuses at most 8 times, because the rays of a light of real size never meet at one point.

Only a volume bends the light, so a material with the refraction `'thin'` or a `thickness` of 0 focuses nothing, and the normals of the mesh shape the caustics, so a smooth sphere gathers the light into one spot and a faceted one into a pattern of facets. The caustics read the depth behind the glass from the tile of the light: the depths of the atlas, or for the lights whose shadow filter keeps moments, `'vsm'` and `'evsm'`, the first moment of the tile before its blur, which is the mean depth of what lies behind each pixel. The portable tier tints the shadows without focusing them and says so once in the log. The caustics draw through caster variants of their own, which the feature `transmission` of `graphics3d.features` keeps, so a material without `caustics` pays nothing for them.

```lua
local graphics3d = require('haylen.graphics3d')

local lens = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0, refraction = 'sphere', thickness = 0.2, caustics = true})
local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.2, widthSegments = 48, heightSegments = 24}))
```

### Shadow intensity

A shadow of a real light is rarely black, since the sky and the walls around it light what it hides. The `shadowIntensity` of a light says how much of its light its shadows hold back, from 1, the default, which holds back all the light that a caster blocks, to 0, which casts no shadow at all. A value between them lets that share of the light through, so the sun of an overcast day casts soft gray shadows at 0.6 while the fill light of a stage keeps its shadows at 0.3 and never doubles the shadow of the key light. The intensity weighs the shadows of the shadow map, the transmittance map, the stencil volumes, the planar shadows and the contact shadows of the light alike, and a change of it draws no tile of the atlas again.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true, shadowIntensity = 0.6})
local fill = world:addLight({type = 'spot', intensity = 20, position = m.vec3(3, 4, 2), direction = m.vec3(-1, -1, -0.5), range = 12, castsShadows = true})
fill.shadowIntensity = 0.3
```

### Shadow casting

Each surface casts the shadows of the lights through the faces that its material names in `shadowFaces`. The default `'auto'` takes the faces that the surface draws, the front faces alone or both faces of a material that is `doubleSided`. The value `'back'` casts from the back faces alone, so a mesh closed on every side casts from the side that faces away from the light, and its lit side never shadows itself however small the biases are. The value `'both'` casts from both faces of a surface that draws only one, such as a roof whose underside the sun sees from below, and `'front'` casts from the front faces of a surface that draws both, such as a leaf that should cast the thin shadow of one side.

The [clip planes](materials.md#cutting-surfaces-with-planes) of a material leave its shadow whole, so a house shown without its roof stays as dark inside as with it. A material whose `clipShadows` is `true` cuts its shadow by the same planes, and light then falls through the opening. A cut caster casts from both of its faces while its `shadowFaces` is `'auto'`, since the light that enters the opening meets the far wall from inside. The `shadows` of a [clip group](materials.md#clip-groups) do the same for the planes of the group. The shadow maps and the planar shadows follow the cut, while a [shadow volume](#shadow-volumes) comes from the edges of the whole mesh and stays whole. The planes of a camera never cut a shadow, and the [caps](materials.md#caps) of a cut cast none.

An instance with `shadowOnly` draws in no view and casts its shadows as any instance does, while its `castsShadows` is `true`. A character seen from its own eyes keeps the shadow of its body without its body in the way of the camera, and a simple shape stands in for the shadow of a detailed one that casts none. A ray of `world:raycast` reaches a shadow only instance only when it asks for hidden instances.

An instance whose `receivesShadows` is `false` takes the whole light of every light, whatever stands between them, through shadow maps, stencil volumes, planar shadows and contact shadows alike, and reads no shadow map, so it also costs less to draw. That suits a far backdrop, a hero who must stay readable in the dark side of a room and the lit particles of an effect. It still casts its own shadow while `castsShadows` is `true`. Meshes, sprites, texts, lines, points, panels and the particles of an emitter all take the option, which matters only to what the lights shade.

```lua
local backdrop = world:add({mesh = hills, materials = {painted}, castsShadows = false, receivesShadows = false})
```

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
local roof = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.3, b = 0.2, a = 1}, shadowFaces = 'both'})
local body = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.capsule({radius = 0.3, height = 1.8})), materials = {graphics3d.newMaterial()}, shadowOnly = true})
```

### Shadow volumes

The `shadowMethod` of a directional, spot or point light picks how it casts its shadows. The default `'map'` draws them through the shadow atlas, soft by the filters above, and two other methods draw hard shadows without the atlas. They take no tile of it and suit a scene that wants sharp shadows at any distance, such as the shadows of a stylized game or of a strong lamp in a dark room.

A light whose method is `'volume'` casts stencil volumes, which give shadows exact to the pixel on every surface, at any distance and with no bias. Only the meshes made with the option `shadowVolume` cast them, since a volume needs a mesh closed on every side, whose every edge joins two triangles that face out. A mesh keeps its shadow volume when it is made: a copy of each triangle with its normal and a thin quad along each edge. Each frame the view draws the volume of each instance that casts shadows, whose faces that look away from the light move away from it, as far as the range of a spot or point light or the `shadowDistance` of a directional light, so the volume holds the space that the mesh hides from the light. The view counts in a stencil image the faces of the volumes that lie behind the surface of each pixel, its back faces up and its front faces down, so a pixel whose count is not 0 lies inside a volume, wherever the camera stands, inside a volume too. That stencil image holds the depth of the G-buffer of the view, which a view with such a light draws. A dynamic, skinned or morphed mesh keeps no shadow volume, since its vertices move after it is made, and its instances cast no volume. A volume holds back the whole light, so an instance casts one while one of its materials is opaque or cut by its alpha, and an instance whose materials all blend casts none.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
local crate = graphics3d.newMesh(graphics3d.primitives.box(), {shadowVolume = true})
world:add({mesh = crate, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0.5, 0})})
world:addLight({type = 'point', intensity = 80, position = m.vec3(1, 3, 1), range = 12, castsShadows = true, shadowMethod = 'volume'})
```

### Planar shadows

A light whose method is `'planar'` flattens every caster onto its `shadowPlane` along the lines from the light and marks the pixels that the flattened casters cover. Only the pixels whose surface lies on that plane take the shadow, so planar shadows fall on a floor or a table and on nothing else, which makes them the cheapest shadows of all, with no mesh to prepare: a skinned or morphed caster casts the shadow of its pose. The front side of the plane faces the light, and the plane lies under the casters, such as the ground under a character. An object that lies on the plane or under it, such as that ground itself, casts no planar shadow, while one that stands partly under the plane casts one from all of it, so keep the casters over the plane. The box of the mesh tells where a caster stands, so a flat mesh on the plane whose vertex shader lifts it, such as moving water, casts nothing until [`mesh:setBounds`](../lua-api/graphics3d.md#meshsetboundsbox) gives it the box that holds its waves.

Volumes and planar shadows hold back the direct light of their light through a channel of the occlusion image of the view, which they share with the [contact shadows](post-processing.md#contact-shadows). So a view gives them to its first three lights that take such a channel, and a light that also asks for contact shadows keeps both in its one channel. They need the features `shadows` and `screenEffects` of `graphics3d.features`, and a device that draws no depth image with a stencil casts none of them and says so once in the log. The shadows of transparent surfaces and the filters of the atlas belong to shadow maps alone. A blended or transmissive surface takes no shadow of a volume or a plane, since the image holds the shadows of the surface behind it.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world:addLight({type = 'directional', direction = m.vec3(-0.5, -2, -0.3), castsShadows = true, shadowMethod = 'planar', shadowPlane = m.plane3d(m.up(), 0)})
```

## Seeing lights and shadows

Two [debug drawings](rendering.md#debug-drawings) show what the lights of a view do, which helps when a corner stays dark or a shadow turns blurry:

- `lights3d` draws every visible light of the world in its own color. A directional light shows a small disk with parallel rays, a point light the sphere of its range, a spot light its inner and outer cone, a rectangle or disk light its outline with the side that shines, and an ambient or a hemisphere light a small sphere at its position.
- `shadows3d` tints the surfaces by the cascade of the sun that they take their shadows from, red for the nearest, then green, blue and yellow, so the place where a cascade ends and the next one takes over shows at once. It also draws the volume that the shadow tile of each spot light and of each side of a point light sees, and what stands outside every volume casts no shadow from that light.

```lua
local debug = require('haylen.debug')

debug.setDrawing('lights3d', true)
debug.setDrawing('shadows3d', true)
```

The tint reads the depth of the surfaces, so it needs one of the features `screenEffects` and `transmission` in `graphics3d.features`, as the lines that test their depth do. The [inspector](../tools/developer-tools.md#the-inspector) lists the lights of a world and edits them while the app runs.
