# 🌍 3D render worlds

This guide explains what the 3D renderer draws: render worlds, the mesh instances that place meshes in them, the materials that say how each surface draws and reflects light, the lights that light a world, how instances and lights keep their handles, how to find what lies under the pointer, how far an instance draws and which level of detail it draws with, how a world tells the renderer what changed and how to move many instances in one call. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#graphics3drenderworldworld) lists every function and property.

## What a render world is

A render world holds mesh instances and lights. An instance places one [mesh](meshes.md) in the world with a world matrix in meters and draws each submesh of the mesh with a material, and a light lights the instances of its world. Each [world of nodes](../lua-api/nodes.md#world), such as the one that a scene owns, holds one render world, which [`graphics3d.renderWorld(world)`](../lua-api/graphics3d.md#graphics3drenderworldworld) returns. A render world knows nothing of nodes or physics, so an app fills it directly, and the 3D tree of its world keeps it through its components. Views draw a world through their [cameras](cameras.md), as the [rendering guide](rendering.md) explains.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local red = graphics3d.newMaterial({baseColor = {r = 1, g = 0.2, b = 0.2, a = 1}})
local marker = world:add({mesh = mesh, materials = {red}, transform = m.compose({0, 0, -5})})
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1)})
```

## Materials

A material says how a surface draws. Its base color, in sRGB like every color of an app, multiplies its base color texture, the colors of the vertices of the mesh and the tint of the instance. Its alpha mode picks how the alpha draws:

| Mode | Use | How it draws |
| --- | --- | --- |
| `'opaque'` | Most surfaces. | The alpha is ignored and the surface hides what lies behind it. |
| `'mask'` | Leaves, fences and grass. | The surface draws only where its alpha reaches `alphaCutoff` and hides what lies behind it there, with the edges of its cut smoothed by the samples of the view, as the [rendering guide](rendering.md#smooth-edges) explains. |
| `'hashed'` | Hair, fur and objects that fade among others. | The surface draws each point where its alpha reaches a threshold of noise, so the share of its points that draws follows its alpha, and temporal antialiasing averages the grain, as the [rendering guide](rendering.md#hashed-alpha) explains. |
| `'blend'` | Glass, smoke and fading objects. | The surface draws over what lies behind it, and the renderer sorts these surfaces from back to front. Its `depthWrite` and `doubleSided` say how its layers show, as the [rendering guide](rendering.md#transparency) explains. |

A lit material with `transmission` lets the light behind it through, bent by its `ior` through the volume that its `refraction` and its `thickness` describe, as glass and water do, as the [rendering guide](rendering.md#transmission-and-refraction) explains.

A material is lit by default: it reflects the lights of its world by the metallic and roughness model of glTF, the model that physically based renderers and 3D tools share, so a model looks the same here as in the tool that made it. Two numbers from 0 to 1 say how its surface reflects light:

| Option | 0 | 1 |
| --- | --- | --- |
| `metallic` | A dielectric, such as plastic, wood, stone or skin, whose base color is the color it scatters, with a faint white reflection on top. This is the default. | A metal, such as gold or steel, which scatters nothing and whose base color tints its reflections. |
| `roughness` | A mirror, whose highlights are small and sharp. | A matte surface, whose highlights spread wide and soft. The default is 0.5. |

A lit material reads more textures at the first texture coordinates of its mesh, as glTF lays them out, and each one changes one part of the surface from point to point:

| Texture | Channels | What it does |
| --- | --- | --- |
| `metallicRoughnessTexture` | Roughness in green, metallic share in blue. | Multiplies `roughness` and `metallic`, so one material holds rusty and polished patches. |
| `normalTexture` | A normal in the space of the tangents of the surface. | Tilts the surface by `normalScale` to show bumps, grooves and scratches that the mesh does not hold. |
| `occlusionTexture` | Occlusion in red. | Darkens the light that comes from every side, the ambient and hemisphere lights, in creases and corners, by `occlusionStrength`. |
| `emissiveTexture` | An sRGB color. | Multiplies `emissiveColor`. |

The metallic and roughness, normal and occlusion textures hold linear values, as the images that tools bake for them do, and a material reads them as they are. An image loads as colors of sRGB unless its options say otherwise, so these textures load with `colorSpace = 'linear'`, and a material refuses one of another color space with a sentence that says so. The base color and emissive textures hold colors in any color space, as the [color space of a texture](../graphics/color.md#the-color-space-of-a-texture) explains. Many tools pack occlusion, roughness and metallic share into the red, green and blue channels of one texture, and a material takes that texture as both `metallicRoughnessTexture` and `occlusionTexture`. A normal texture follows the tangents of the mesh when the mesh has them, and otherwise the directions in which its texture coordinates grow, so a mesh made with `generateTangents` matches the tool that baked the texture exactly.

A lit material gives off light too: its `emissiveColor`, in sRGB, times its `emissiveStrength`, in candela per square meter, whatever lights reach it, as a screen, a lamp shade or lava does. The default emissive color is black, so a material gives off nothing until it asks.

```lua
local assets = require('haylen.assets')

local surface = assets.texture('textures/panel-surface.png', {filter = 'linear', colorSpace = 'linear'})
local panel = graphics3d.newMaterial({
    baseColorTexture = assets.texture('textures/panel-color.png', {filter = 'linear'}),
    metallicRoughnessTexture = surface,
    occlusionTexture = surface,
    normalTexture = assets.texture('textures/panel-normal.png', {filter = 'linear', colorSpace = 'linear'}),
    emissiveTexture = assets.texture('textures/panel-lights.png', {filter = 'linear'}),
    emissiveColor = {r = 1, g = 1, b = 1, a = 1},
    emissiveStrength = 4,
})
```

A material whose `model` is `'unlit'` ignores the lights and shows its color as it is, which suits a user interface in 3D, a sky, a hologram or a scene drawn with the colors of its vertices.

```lua
local gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.34, a = 1}, metallic = 1, roughness = 0.3})
local rubber = graphics3d.newMaterial({baseColor = {r = 0.1, g = 0.1, b = 0.1, a = 1}, roughness = 0.9})
local screen = graphics3d.newMaterial({model = 'unlit', baseColorTexture = picture})
```

A material is a shared handle. Every instance that names one material draws with it, so a change to the material shows on all of them from the next frame, which is how an app flashes every enemy at once. Make another material for a surface that must look different.

The materials of an instance follow the submesh slots of its mesh: the first material draws the slot 1, the second the slot 2, and the last material draws every slot past the list, so an instance with one material draws its whole mesh with it.

## Lights

A light lights every lit surface of its world. The function `world:addLight` adds one and returns a `LightInstance3D`, whose properties read and write the world like those of an instance. Lights use physical units, so the same light looks the same through every camera, and the exposure of the camera decides how bright the image is:

| Type | What it is | Intensity |
| --- | --- | --- |
| `'directional'` | Light from far away along its `direction`, as the sun gives. Its position does not matter. This is the default. | Lux, the light that reaches a surface that faces it. |
| `'point'` | Light from its `position` into every direction, as a bulb gives. | Candela, which fades with the square of the distance and reaches 0 at its `range`. |
| `'spot'` | Light from its `position` into a cone around its `direction`, as a flashlight gives. The cone is full up to its `innerConeAngle` and fades to nothing at its `outerConeAngle`, both in radians from its direction. | Candela, as a point light. |
| `'ambient'` | The same light on every surface from every side, which surfaces scatter and reflect as a sky of its color. | Lux. |
| `'hemisphere'` | The light of the sky on the surfaces that face against its `direction` and the light of the ground, `groundColor`, on those that face along it, blended between them, which smooth surfaces mirror by the side their reflection points to. | Lux. |
| `'rectangle'` | Light from every point of one side of a rectangle of its `size` in meters around its `position`, facing its `direction`, with its width along its `widthAxis`, as a window, a light panel or a screen gives. Highlights take the shape of the rectangle, and its light reaches 0 at its `range` from its position. It casts no shadows. | Nits, the luminance of its lit side. |

The `direction` of a light is where its light travels, so a sun high in the sky points down, and the default direction is straight down. A world keeps the direction at a length of 1. The colors of a light are sRGB, like every color of an app.

```lua
local lamp = world:addLight({type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 20, position = m.vec3(0, 2, 0), range = 6})
local sky = world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8})
lamp.position = m.vec3(1, 2, 0)
lamp.visible = false
world:removeLight(sky)
```

At an exposure of 1, the default of a camera, a directional light of pi lux, about 3.14, lights a white surface that faces it to about white. A camera with a physical lens and settings exposes the light of the real world instead: the sun gives about 100,000 lux, a room about 300 lux and a bulb of 100 watts about 130 candela.

A rectangle light lights a surface as the reflection of the surface gathers the light of the whole rectangle, its soft diffuse light and highlights that stretch with the shape of the rectangle, through a table of linearly transformed cosines: a cosine turned and stretched by a matrix to match the reflection of each roughness at each angle of the view, whose integral over the rectangle has a closed form, so a surface pays one lookup of the table and the corners of the rectangle, not one sample for each point of it. The module `haylen_art.ltc_tables` of the tooling fits the table for the reflection of the mesh program and writes `engine/data/ltc-ggx.bin`, which the engine embeds. The `widthAxis` turns to cross the `direction` at a length of 1. A rectangle light that asks to cast shadows raises `A rectangle light casts no shadows, so it cannot ask to cast them.`

```lua
local panel = world:addLight({type = 'rectangle', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 40, position = m.vec3(0, 2.8, 0), direction = m.vec3(0, -1, 0), size = m.vec2(1.2, 0.6), widthAxis = m.vec3(1, 0, 0), range = 12})
```

The ambient and hemisphere lights reach every surface, so they fill the sides that the other lights miss, as the light that bounces around a real place does. The [rendering guide](rendering.md#lights) explains which lights each view takes.

## Light profiles

A real lamp sends its light unevenly: a desk lamp throws a bright circle down and leaves the ceiling dark, and a wall washer spreads a fan of light along the wall. The makers of lamps measure this and publish it as an IES file of LM-63, a text file with the candela of the lamp along a grid of directions. A point light shines by such a profile through its `profile`, a [`LightProfile3D`](../lua-api/graphics3d.md#lightprofile3d), so the light of a scene looks like the lamps that the scene shows. The `intensity` of the light is then the one of its brightest direction, which the `peakIntensity` of the profile gives for the lamp as it was measured, and every other direction takes its share of it. The vertical angles of the profile run from the `direction` of the light, and its horizontal angles run around the direction from its `widthAxis`, so a profile that is not round turns with the light.

The engine reads the files of LM-63-1995, LM-63-2002 and LM-63-2019 with the photometry of type C, the one of almost every lamp of a building, and of type B, the one of floodlights, and refuses the photometry of type A, which cars use, with a sentence that says to export the file with type C. It samples every file on one grid of 64 vertical and 16 horizontal angles, normalized to the brightest direction, and the light of a surface blends the four nearest directions of the grid, so a profile costs one lookup for each light of a surface. The lights of one world shine by at most 8 different profiles, and any number of lights may share one. An IES file of the package loads as the asset `lightProfile3d`, which the `light3d` component of a node takes by its path, and `graphics3d.newLightProfile` reads the text of a file that the app downloaded.

```lua
local assets = require('haylen.assets')

local profile = assets.load('lamps/desk.ies')
local lamp = world:addLight({type = 'point', intensity = profile.peakIntensity, position = m.vec3(0, 2.2, 0), direction = m.vec3(0, -1, 0), range = 12, profile = profile})
local hall = tree:add({name = 'hall lamp', position = m.vec3(4, 3, 0), rotation = m.fromEuler(m.vec3(-math.pi / 2, 0, 0))})
hall:addComponent('light3d', {type = 'point', intensity = 900, range = 15, profile = 'lamps/wall-washer.ies'})
```

A glTF file of `EXT_lights_ies` places profiled lights on its nodes, which a [model](models.md#cameras-and-lights-of-a-file) turns into lights of its nodes.

## Shadows

A directional, spot or point light casts shadows when its `castsShadows` is `true`. Every instance casts a shadow unless its own `castsShadows` is `false`, which suits a particle or an object of the user interface. Blended and transmissive surfaces cast lighter shadows tinted by what they let through, as the [rendering guide](rendering.md#shadows-of-transparent-surfaces) explains. The `shadowIntensity` of a light softens all of its shadows, the `shadowFaces` of a material picks the faces that cast, and an instance with `shadowOnly` casts its shadow without drawing, as the [rendering guide](rendering.md#shadow-casting) explains. A light whose `shadowMethod` is `'volume'` casts the shadows of the meshes made with `shadowVolume`, and one whose method is `'planar'` flattens every caster onto its `shadowPlane`, such as a floor, as the [rendering guide](rendering.md#planar-shadows) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1), castsShadows = true})
local torch = world:addLight({type = 'spot', intensity = 200, position = m.vec3(0, 3, 0), range = 12, outerConeAngle = 0.5, castsShadows = true})
local window = world:add({mesh = pane, materials = {glass}, castsShadows = false})
```

A light that casts shadows takes these options:

| Option | Default | What it does |
| --- | --- | --- |
| `shadowMethod` | `'map'` | How the light casts: `'map'` through the shadow atlas with the filters below, `'volume'` through stencil volumes for hard shadows exact to the pixel, or `'planar'` flattened onto `shadowPlane`, the cheapest. The [rendering guide](rendering.md#shadow-volumes) compares them. |
| `shadowPlane` | the plane `y = 0` | The plane that planar shadows fall on, with its front side toward the light. |
| `shadowCascades` | `4` | The cascades of a directional light, from 1 to 4. Each cascade covers a part of the view, the nearest ones in more detail, so more cascades keep near shadows sharp up to a long distance. |
| `shadowDistance` | `50` | The distance from the camera in meters where the shadows of a directional light fade out. A shorter distance gives sharper shadows. |
| `shadowBias` | `1` | How far each point moves toward the light before it looks up its shadow, in texels of the shadow map. |
| `shadowNormalBias` | `1` | How far each point moves along the normal of its surface before it looks up its shadow, as a share of the reach of the filter of the shadows, which grows as the surface turns away from the light. |
| `shadowFilter` | `'pcf'` | How the edges of the shadows soften: `'pcf'` for an even edge a few texels wide, `'pcss'` for an edge that softens away from the caster as a light of a real size casts it, and `'vsm'` or `'evsm'` for an even soft edge as wide as `shadowBlur`. The [rendering guide](rendering.md#shadow-filters) compares them. |
| `sourceRadius` | `0.05` | The radius in meters of the source of a spot or point light, which widens the penumbra of `'pcss'`. |
| `sourceAngle` | `0.0093` | The angle in radians that the source of a directional light covers in the sky, the size of the sun by default, which widens the penumbra of `'pcss'`, up to 0.5. |
| `shadowBlur` | `2` | The radius in texels of the blur of the moments of `'vsm'` and `'evsm'`, from 0 to 8. |
| `shadowIntensity` | `1` | How much light the shadows hold back, from 0 for none to 1 for all the light that a caster blocks. |

The biases keep a surface from shadowing itself, which shows as stripes or dots, called shadow acne. Raise them when acne shows, and lower them when shadows start a little away from the objects that cast them. A spot light that casts shadows keeps its `outerConeAngle` below a right angle, since one shadow map covers its cone. The [rendering guide](rendering.md#shadows) explains how views draw shadows.

A directional, spot or point light whose `contactShadows` is `true` also takes the contact shadows of the views whose cameras name the effect `contactShadows`: the short shadows where surfaces meet, which the texels of a shadow map are too coarse for, for the first three such lights of a view, as the [rendering guide](rendering.md#contact-shadows) explains.

```lua
local lamp = world:addLight({type = 'point', intensity = 60, position = m.vec3(0, 1.5, 0), range = 6, contactShadows = true})
```

A directional, spot or point light whose `lensFlare` is `true` shows the flare of a lens in the views whose cameras name the effect `lensFlares`, as the [rendering guide](rendering.md#lens-flares) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -0.4, -1), lensFlare = true})
```

A directional, spot or point light whose `lightShafts` is `true` casts the rays of light through a hazy air in the views whose cameras name the effect `lightShafts`, as the [rendering guide](rendering.md#light-shafts) explains.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.2, -0.15, 1), lightShafts = true})
```

## Instances and their handles

The function `world:add` returns a `MeshInstance3D`, whose properties read and write the world. The handle stays valid until the instance is removed. A removed instance reads `valid` as `false`, and its other properties raise an error. A later instance never takes the handle of a removed one, so a handle that an app kept by mistake never moves another object. An instance keeps its world alive, and a world takes only its own instances.

```lua
marker.tint = {r = 1, g = 1, b = 0.5, a = 1}
marker.visible = false
world:remove(marker)
print(marker.valid) -- false
```

The `castsShadows` of an instance, `true` by default, says whether it casts the shadows of the lights that cast them. The `shadowOnly` of an instance, `false` by default, keeps it out of every view while it still casts them. The `layers` of an instance pick the cameras that see it: a camera draws the instances whose `layers` share a bit with its own, so an app can keep a view model or a minimap marker out of the main view.

A light keeps its handle the same way: `world:removeLight` removes it, a removed light reads `valid` as `false`, and a later light never takes the handle of a removed one.

## Picking

Picking finds the instance under the pointer or along any ray, such as the object a person taps, the spot a tool paints on or the ground under a cursor. The function `world:raycast` returns the hit closest to the start of a `Ray3D`, or `nil`, `world:raycastAll` returns the list of the hits of every instance that the ray meets, from its start, and `camera:ray` makes the ray under a point of the screen. A hit tells the instance, the copy of its batch, the submesh and the triangle it hit, the point and the normal in the world, the smooth normal and the texture coordinate at that point, whether the ray met the front of the triangle and its distance. It tests the real triangles of each mesh, so a tap on the gap of a ring or the hole of a doughnut passes through to what lies behind.

Only meshes made with `pickable = true` take part, since a pickable mesh keeps its triangles on the CPU besides the GPU. The ray reaches only the instances whose `layers` share a bit with the `layers` of its options, every layer by default, and only the visible instances unless its option `hidden` is `true`. It tests the sphere around each instance first, the sphere of each copy of a batch next, and then the tree of triangles of its mesh, which the mesh builds at its first pick and a dynamic mesh builds again at the first pick after an update, so a world of many instances answers fast. The function `mesh:raycast` casts a ray in the space of the mesh, without a world.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local selected

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') then
            local x, y = input.mousePosition()
            local hit = world:raycast(camera:ray(x, y), {layers = 1})
            if selected then
                selected.outline = nil
            end

            selected = hit and hit.instance
            if selected then
                selected.outline = {color = {r = 1, g = 0.8, b = 0.2, a = 1}, width = 3}
            end
        end
    end,
})
```

The selected instance shows by its [outline](rendering.md#outlines), a line of a constant width around its silhouette. The [spatial guide](spatial.md#exact-ray-casts-against-meshes) explains the tree of triangles that a ray walks, and the physics casts rays against bodies, which are shapes of their own and not the meshes that draw.

## Draw distances and levels of detail

An instance draws only between its `minDistance` and its `maxDistance`, measured from the camera to the center of its `bounds`, so grass and small props stop drawing far away and a world draws only what a person can see. The defaults, `0` and `math.huge`, draw it at every distance. The counter `distanceCulled3D` of the statistics counts the instances past their draw distances in the last frame.

A mesh with levels of detail, which `lods` of `graphics3d.newMesh` or `meshTools.generateLods` gives it, draws with a simpler level when it covers a small share of the narrower side of the view, the height of a wide view and the width of a tall one, so a phone held upright picks the same levels as one held sideways. The renderer measures that share for each instance in each view, multiplies it by the `lodBias` of the instance and picks the level whose `screenSize` holds it, so a bias above 1 keeps the finer levels longer for a hero object and a bias below 1 moves a crowd to the coarser levels sooner. A level changes only once the share passes its screen size by a margin of 10 percent, so an instance that stands at the edge of a level never flickers between two. The property `lodLevel` reads the level that the instance drew with last, and the counter `lodDraws3D` counts the instances drawn at a coarser level. A shadow casts with the level that the views drew its instance with last, so the shadow matches the surface.

```lua
local tree = world:add({mesh = treeMesh, materials = {bark, leaves}, maxDistance = 120})
local statue = world:add({mesh = statueMesh, materials = {stone}, lodBias = 2})
print(statue.lodLevel) -- 0 while it is large on the screen
```

## Occluders

An occluder is a shape that hides what lies behind it, such as a wall, a floor between two stories, a house or a large rock, so a camera skips the instances it cannot see through it. The app adds it with `world:addOccluder`, as a rectangle or as a mesh, and draws the wall or the rock itself with instances of its own, so an occluder never reaches the GPU. A rectangle has a `size` in meters on the plane of `x` and `y` of its `transform` and hides from both of its sides. The option `layers` limits an occluder to the cameras whose layers share a bit with its own.

```lua
local m = require('haylen.math')

local wall = world:add({mesh = wallMesh, materials = {brick}, transform = m.compose({0, 2, -10})})
local hider = world:addOccluder({transform = m.compose({0, 2, -10}), size = m.vec2(20, 4)})
print(world.occluderCount) -- 1
```

The mesh of an occluder comes from the mesh that draws, through `graphics3d.newOccluderMesh`. It keeps only a few triangles of the shape and pulls the surface of a solid a little inward, so the occluder always lies inside what it stands for and never hides more than it. Many occluders share one mesh, such as the houses of one kind in a town.

```lua
local rock = graphics3d.primitives.icosphere({radius = 3, subdivisions = 4})
local rockMesh = graphics3d.newMesh(rock)
local rockShape = graphics3d.newOccluderMesh(rock, {triangles = 100})
for _, place in ipairs(places) do
    world:add({mesh = rockMesh, materials = {stone}, transform = place})
    world:addOccluder({mesh = rockShape, transform = place})
end
```

In every frame each camera draws the occluders that cover the most of its sight, at most 128 of them with 32,768 triangles, into a small image of depth on the CPU, spread over the worker threads. It then skips an instance only when the whole sphere around it lies behind that image. A cell of the image counts only where one occluder covers all of it, so nothing that shows past an edge or through a gap is ever lost, while an instance that shows less than a cell of the image, 1 part in 256 of the longer side of the view, may still draw. The image reads nothing from the GPU and nothing from the frame before, so it is right in the first frame, after the camera jumps and on every device. The counter `occlusionCulled3D` of the statistics counts the instances that occluders hid in the last frame.

These rules give the most out of occluders:

- A rectangle hides no more than it covers, so a wall with a door is two or three occluders around the door.
- Two occluders side by side leave a thin line open where they meet, so the parts of one long wall hide best as one rectangle or one mesh.
- A thin or holed shape, such as a fence or a tree, hides nothing and is no occluder.
- A solid hides only from outside, so a camera inside it sees everything. The mesh of a room whose sides face into it hides what lies outside of the room.
- An instance with an outline and the instances of a pass over every surface show through walls, so occluders never skip them.
- The views of a group camera and the two eyes of a stereo camera share their draws, so an instance leaves them only when it is hidden from every one of them.

A camera whose `occlusionCulling` is `false` asks no occluder, which saves the test in a view where little hides, such as a map seen from above.

## Culling on the GPU

The CPU tests a batch as one sphere, since going through a hundred thousand copies in every frame costs more than it saves. A device with compute programs and indirect draws tests the copies themselves: a draw of 512 copies or more hands its copies to a compute program, which keeps those that show and writes their count into an indirect draw. So the vertices of a meadow run only for the grass in front of the camera, with one draw call for the whole batch and no work of the CPU for a copy.

Each copy of a large batch goes through these tests:

1. The frustum of the camera, or of the group camera, by the sphere of the mesh around the copy.
2. The sides of each cascade of the sun, for the copies that cast shadows into it.
3. The occluders of the view, for opaque and masked surfaces with the default depth test. The view first draws the depth of its largest opaque surfaces, at most 64 of them, such as the walls and the ground, and builds a pyramid of the farthest depth of every part of the view, which tells in a few reads whether anything of a copy shows.

A run of many instances of one mesh and one material takes the third test too, while the CPU tests its frustum. The surfaces that hide copies need no setup, unlike the [occluders](#occluders) of the world, which work on every device and skip whole instances and whole batches before the GPU hears of them. The depth is that of the frame itself, never of the frame before, so a copy that shows is never lost, also in the first frame after the camera jumps.

```lua
world:setBatch(grass, copies)
print(debug.stats().rendering.testedCopies3D) -- The copies that the GPU tested in the last frame.

grass.culled = false -- Draws every copy, for a surface whose hook moves the vertices far away.
camera.occlusionCulling = false -- Keeps the tests of the frustum and leaves out those of occluders.
```

The sphere of a copy comes from the bounds of the mesh. A surface shader that moves the vertices out of them, such as grass that leans in a strong wind, takes a mesh whose [bounds](../lua-api/graphics3d.md#meshsetboundsbox) hold the whole motion, or a copy may leave at the edge of the view while a part of it still shows.

These draws keep every copy: skinned and morphed meshes, [shells](surfaces.md#shells), [contours](rendering.md#contours), blended surfaces, whose copies draw in their order, the shadows of spot and point lights, and the two eyes that draw in one pass. A device without compute programs or indirect draws draws every copy of a batch that the view reaches, with the same image, as the [table of indirect draws](../graphics/rhi.md#indirect-draws) lists for each graphics API.

## What a world keeps

A world keeps its instances and its lights in contiguous arrays, one entry for each instance at the same place in every array, so the renderer walks them without chasing pointers. A removal moves the last instance or light into the place it leaves, so the arrays stay packed. Each instance also keeps the sphere around it in the world, which the renderer reads to skip what a camera cannot see.

The renderer keeps the data of every instance on the GPU between frames. A world lists the places whose transform or tint changed since the renderer last took them, each place once, so a frame where nothing moved sends nothing to the GPU, and a frame where ten instances moved sends ten. A transform or a tint that an instance already holds is no change, and so is a teleport to the place it holds, so an app that hands over every transform in every frame still sends only the instances that moved.

## Moving many instances

An app that moves many instances each frame, such as a crowd or a field of debris, keeps them in a list of `world:newInstanceList` and moves them in one call with `world:setTransforms`, which reads 16 floats for each instance from a `FloatBuffer`, its world matrix by columns. The engine reads the list in place, so one call crosses from Lua into the engine once and walks no Lua table, instead of once for each instance. Nothing moves when an instance or a matrix is refused, so a mistake never leaves half of a crowd moved.

```lua
local collections = require('haylen.collections')

local rocks = world:newInstanceList()
local buffer = collections.newFloatBuffer(16 * 64)
for index = 1, 64 do
    rocks:add(world:add({mesh = mesh, materials = {red}}))
    local base = (index - 1) * 16
    buffer[base + 1], buffer[base + 6], buffer[base + 11], buffer[base + 16] = 1, 1, 1, 1
    buffer[base + 13] = index
end
world:setTransforms(rocks, buffer)
```

Bodies of [3D physics](physics.md) and [3D nodes](nodes.md) hand over their transforms as 7 floats each, the position and the rotation, which `world:writeTransforms` reads as they are. Each instance keeps its scale, the one of the last matrix it took, so a crate mesh made at one size and scaled up stays scaled, and the option `scale` places the bodies of a world built at another scale than meters, moving and sizing every instance by the same factor. So one call reads every body into a buffer, one call places every instance from it, and no Lua runs for each body. The bodies at rest hold their transforms, so they cost the GPU nothing. A scene of nodes hands over nothing at all through the [mesh component](#meshes-of-nodes), as the `STR-008` test of the test project shows with thousands of toys in a bin.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local physics = physics3d.world(nodesWorld, {interpolate = true})
local crates, meshes = physics:newBodyList(), world:newInstanceList()
for index = 1, 64 do
    crates:add(physics:addBody({shape = physics3d.newBox({1, 1, 1}), position = {index, 2, 0}}))
    meshes:add(world:add({mesh = mesh, materials = {red}}))
end
local places = collections.newFloatBuffer(7 * 64)

function scene:update()
    physics:readTransforms(crates, places, 1, true)
    world:writeTransforms(meshes, places)
end
```

## Meshes of nodes

A scene built of 3D nodes shows a mesh at a node with the `mesh3d` component instead of code that copies the transform of every node to its instance each frame. The tree of a [world](../lua-api/nodes.md#world) shows its meshes in the render world of the same world, and `graphics3d.setMesh(component, mesh, materials)` gives a component the mesh and the materials it shows. Before each frame draws, the engine adds the instances that wait and places only the instances of the nodes whose world transform or visibility changed, so a scene of thousands of still meshes costs nothing to keep in place, and a frame of still nodes allocates nothing. The instance shows while its component is `visible` and its node is visible in the hierarchy, and it goes with its node, its component or its world. With the [`body3d` component of 3D physics](physics.md#bodies-made-of-nodes) on the same node, a crate falls and its mesh follows without a line of code each frame:

```lua
local world = scene.world(self)
physics3d.world(world)
local wood = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.4, b = 0.2, a = 1}})
local tree = nodes3d.tree(world)
local crate = tree:add({position = m.vec3(0, 3, 0)})
crate:addComponent('body3d', {size = m.vec3(1, 1, 1)})
graphics3d.setMesh(crate:addComponent('mesh3d'), graphics3d.newMesh(graphics3d.primitives.box()), {wood})
```

In C++, `Graphics3DPlugin::getRenderWorld` gives a `nodes::World` its render world, `Graphics3DPlugin::getMeshType` names the component type and `Graphics3DPlugin::setMesh` gives a component its mesh.

## Things with instances of their own

A sprite, a text or an effect of a plugin needs more than one place in a world: it makes its own meshes and materials and changes them as it plays. In C++ such a thing is a `RenderWorld3D::Part`, which `RenderWorld3D::addPart` adds to one world at a time. Before a view draws the world, the world asks each part to bring its instances up to date in `prepare`, and a part that leaves takes its instances out in `leave`. So its setters only note what changed, and a part that holds still costs one call. The [sprites and texts](billboards.md) of the engine are such parts, and a plugin writes its own the same way.

```cpp
class Beacon final : public haylen::graphics3d::RenderWorld3D::Part {
  public:
    explicit Beacon(haylen::graphics3d::RenderWorld3D::InstanceOptions value) : options(std::move(value)) {}

    void prepare(haylen::graphics3d::RenderWorld3D& holder) override {
        if (!holder.contains(instance)) {
            instance = holder.add(options);
        }
    }

    void leave(haylen::graphics3d::RenderWorld3D& holder) noexcept override {
        if (holder.contains(instance)) {
            holder.remove(instance);
        }
    }

  private:
    haylen::graphics3d::RenderWorld3D::InstanceOptions options;
    haylen::graphics3d::MeshInstance3D instance;
};
```

## Lights of nodes

A lamp on a cart, a torch in a hand or the headlights of a car ride on their nodes through the `light3d` component, so no code moves a light each frame. The component holds the options of a light as its properties, such as its `type`, `color`, `intensity` and `range`, and before each frame draws, the engine places its light in the render world of the tree at the node: at the world position of the node, shining along the negative z axis of the node, the way a spot light of a glTF file points. The render world keeps the version of a light that holds still, so a still lamp costs no work. A node that goes off turns its light dark, and the light leaves with its component, its node or its world. A model places every light of the `KHR_lights_punctual` and `EXT_lights_ies` extensions of its file this way, as the [models guide](models.md#cameras-and-lights-of-a-file) explains.

```lua
local tween = require('haylen.tween')

local tree = nodes3d.tree(scene.world(self))
local cart = tree:add({name = 'cart', position = m.vec3(-4, 0, 0)})
local lantern = cart:add({name = 'lantern', position = m.vec3(0, 1.5, 0)})
lantern:addComponent('light3d', {type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 30, range = 6})
tween.to(cart, 3, {x = 4})
```

In C++, `Graphics3DPlugin::getLightType` names the component type, and `Graphics3DPlugin::setLight` and `Graphics3DPlugin::getLight` give a component the `RenderWorld3D::LightOptions` it shines with and read them, with the errors of `RenderWorld3D::addLight`.

## Skinned and morphed instances

An instance of a [skinned or morphed mesh](meshes.md#skinned-and-morphed-meshes) takes its own pose, so a hundred instances of one character mesh walk at a hundred different moments. An instance starts in the shape that its mesh was made in, with the identity for each joint and every morph weight at 0, and the GPU bends it in every pass that draws it: the views, the shadows it casts and the motion of temporal antialiasing and motion blur, which follow its last pose to the new one.

- `instance:setPose(skin, pose)` bends it by a pose of a [skin](animation.md#skins-and-palettes), as of the last `pose:computeModelMatrices()`.
- `instance:setPalette(buffer, first)` bends it by the rows of a palette in a `FloatBuffer`, 12 floats for each joint from the position `first`, as `skin:palette` and `batch:readPalettes` write them, so a [crowd](animation.md#crowds) poses every character in one call and hands each its palette.
- `instance:readPalette(buffer, first)` writes its palette into a buffer.
- `instance.dualQuaternions`, `false` by default, bends it by dual quaternions instead of matrices, which the GPU takes from the rotation and the translation of the matrix of each joint. Blended matrices shrink a joint that twists, such as a wrist that turns or a shoulder that rolls, into a thin candy wrapper, and blended dual quaternions keep its volume. A dual quaternion holds no scale, so a joint that the pose scales bends without its scale, and a palette that scales an axis of a joint to zero, such as a joint collapsed to hide a part, raises an error, since it holds no rotation.
- `instance.morphWeights` reads and writes the weights of its morph targets as a list, and `instance:writeMorphWeights(buffer, first)` takes them from a `FloatBuffer`, one for each target, which may lie below 0 or above 1 as glTF allows.

The mesh takes the first matrices of a palette, one for each of its joints, so the palette of a whole skin bends a mesh whose vertices name only some of its joints. The sphere around a posed instance follows the spheres of its joints, and morph weights grow it by the farthest that their targets move a vertex, so culling and shadows keep seeing a character that stretches its arms. Picking meets a skinned or morphed mesh in the shape that it was made in, and [`meshTools.pose`](../lua-api/graphics3d.md#mesh-tools) gives the posed shape where a ray must meet the pose. The copies of a [batch](surfaces.md#batches) of a skinned or morphed instance take its palette and its weights, so every copy shows its pose, and a crowd whose members each take a pose of their own draws them as instances, which the renderer still draws together in one call for each mesh and material.

```lua
local animation3d = require('haylen.animation3d')
local scene = require('haylen.scene')

local pose = animation3d.newPose(skeleton)
local knight = world:add({mesh = knightMesh, materials = {armor}})
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        pose:sample(walk, time % walk.duration)
        pose:computeModelMatrices()
        knight:setPose(skin, pose)
        knight.morphWeights = {0.5 + 0.5 * math.sin(time * 2)}
    end,
})
```

A frame where no palette and no weight changed sends nothing of them to the GPU, and a frame that poses many instances sends their palettes and weights in one upload. Each instance keeps its palette and weights in memory of its own while the world draws it, so a steady frame allocates nothing.

A device that runs compute programs and reads storage buffers in its vertex stages, on the [modern tier](rendering.md#tiers), bends each skinned or morphed instance that casts shadows once in a frame where its pose changed, in the compute program of the shader package `preskin3d`, which writes the positions of its vertices into a storage buffer of the world before the first shadow map draws. So the cascades of the sun and the six faces of a point light read those positions instead of bending the vertices again in each map, and a character that seven maps see bends once. The views, whose surfaces also need the normals, the tangents and the last pose, bend their vertices themselves, and so do the casters of the [transmittance map](rendering.md#shadows-of-transparent-surfaces) and the casters of a [surface shader](surfaces.md) whose variants leave out `preskinned`. A device without compute or without storage buffers in its vertex stages, such as WebGL2 and OpenGL ES 3.0, bends the vertices in every shadow map. A world keeps bent positions for up to 16777216 vertices of its skinned and morphed instances, or fewer where the storage buffers of the device hold less, and a mesh bends in one dispatch of 64 vertices to a workgroup, so a world or a mesh past what the device bends raises an error that says what to do.

## From C++

`graphics3d::RenderWorld3D` holds the same instances with `graphics3d::MeshInstance3D` handles and the same lights with `graphics3d::LightInstance3D` handles, and `graphics3d::Material3D` the same materials. The function `RenderWorld3D::setTransforms` takes a span of `math::Mat4` or a span of floats, `RenderWorld3D::writeTransforms` takes a span of 7 floats for each instance in the layout of `RenderWorld3D::kTransformFloats` and a `RenderWorld3D::TransformOptions` with its `scale`, `RenderWorld3D::setLight` replaces the `RenderWorld3D::LightOptions` of a light, and `RenderWorld3D::getInstances` and `RenderWorld3D::getLights` give the arrays that a renderer of a plugin reads. The function `RenderWorld3D::raycast` takes a `math::Ray3D` and a `RenderWorld3D::RaycastOptions` and returns an optional `RenderWorld3D::Hit`, `RenderWorld3D::setDrawDistance` and `RenderWorld3D::setLodBias` set what the options of `add` set, and `RenderWorld3D::getLodLevel` reads the level that an instance drew with last. The functions `RenderWorld3D::setPalette`, which takes a span of `math::Mat4` or of rows of floats, `RenderWorld3D::setPose` and `RenderWorld3D::setMorphWeights` pose an instance, `RenderWorld3D::setDualQuaternions` and `RenderWorld3D::hasDualQuaternions` set and read how its skin bends, and `RenderWorld3D::getPalette` and `RenderWorld3D::getMorphWeights` read its pose.

```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"

haylen::graphics3d::RenderWorld3D world;
const haylen::graphics3d::MeshInstance3D crate = world.add({.mesh = mesh, .materials = {haylen::graphics3d::Material3D::create()}});
world.setTint(crate, haylen::math::Color{.r = 0.8F, .g = 0.6F, .b = 0.4F, .a = 1.0F});
const haylen::graphics3d::LightInstance3D lamp = world.addLight({.type = haylen::graphics3d::RenderWorld3D::LightType::Point, .intensity = 20.0F, .position = {0.0F, 2.0F, 0.0F}, .range = 6.0F});
```
