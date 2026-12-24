# 🧱 3D materials

This guide explains the materials that give the surfaces of 3D their look: the base color, metal and roughness of a surface, its textures, the models that shade it, the layers of cloth, lacquer, wax and films that a lit surface wears, its relief, its transparency, the planes that cut it open and the material files that tools write. The [lighting guide](lighting.md) covers the light that reaches a surface, the [environment guide](environment.md) the sky that it mirrors, and the [shaders guide](shaders.md) the surfaces that a shader of the app shades. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#material3d) lists every property.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.5}))
local brass = graphics3d.newMaterial({baseColor = m.color('#C9A45C'), metallic = 1, roughness = 0.3})
world:add({mesh = ball, materials = {brass}, transform = m.compose({0, 0.5, 0})})
```

## What a material says

A material says how a surface draws. Its base color, in sRGB like every color of an app, multiplies its base color texture, the colors of the vertices of the mesh and the tint of the instance. Its alpha mode picks how the alpha draws:

| Mode | Use | How it draws |
| --- | --- | --- |
| `'opaque'` | Most surfaces. | The alpha is ignored and the surface hides what lies behind it. |
| `'mask'` | Leaves, fences and grass. | The surface draws only where its alpha reaches `alphaCutoff`, nowhere with a cutoff above 1, and hides what lies behind it there, with the edges of its cut smoothed by the samples of the view, as the [rendering guide](rendering.md#smooth-edges) explains. |
| `'hashed'` | Hair, fur and objects that fade among others. | The surface draws each point where its alpha reaches a threshold of noise, so the share of its points that draws follows its alpha, and temporal antialiasing averages the grain, as [Hashed alpha](#hashed-alpha) explains. |
| `'blend'` | Glass, smoke and fading objects. | The surface draws over what lies behind it, and the renderer sorts these surfaces from back to front. Its `depthWrite` and `doubleSided` say how its layers show, as [Transparency](#transparency) explains. |

A lit material with `transmission` lets the light behind it through, bent by its `ior` through the volume that its `refraction` and its `thickness` describe, as glass and water do, as [Transmission and refraction](#transmission-and-refraction) explains.

A material is lit by default: it reflects the lights of its world by the metallic and roughness model of glTF, the model that physically based renderers and 3D tools share, so a model looks the same here as in the tool that made it. Two numbers from 0 to 1 say how its surface reflects light:

| Option | 0 | 1 |
| --- | --- | --- |
| `metallic` | A dielectric, such as plastic, wood, stone or skin, whose base color is the color it scatters, with a faint white reflection on top. This is the default. | A metal, such as gold or steel, which scatters nothing and whose base color tints its reflections. |
| `roughness` | A mirror, whose highlights are small and sharp. | A matte surface, whose highlights spread wide and soft. The default is 0.5. |

A lit material reads more textures at the first texture coordinates of its mesh, as glTF lays them out, and each one changes one part of the surface from point to point:

| Texture | Channels | What it does |
| --- | --- | --- |
| `metallicRoughnessTexture` | Roughness in green, metallic share in blue. | Multiplies `roughness` and `metallic`, so one material holds rusty and polished patches. |
| `normalTexture` | A normal in the space of the tangents of the surface, with [green toward the top of the image](coordinates.md#normal-textures). | Tilts the surface by `normalScale` to show bumps, grooves and scratches that the mesh does not hold. |
| `occlusionTexture` | Occlusion in red. | Darkens the light that comes from every side, the ambient and hemisphere lights, in creases and corners, by `occlusionStrength`. |
| `emissiveTexture` | An sRGB color. | Multiplies `emissiveColor`. |

The metallic and roughness, normal and occlusion textures hold linear values, as the images that tools bake for them do, and a material reads them as they are. An image loads as colors of sRGB unless its options say otherwise, so these textures load with `colorSpace = 'linear'`, and a material refuses one of another color space with a sentence that says so. The base color and emissive textures hold colors in any color space, as the [color space of a texture](../graphics/color.md#the-color-space-of-a-texture) explains. Many tools pack occlusion, roughness and metallic share into the red, green and blue channels of one texture, and a material takes that texture as both `metallicRoughnessTexture` and `occlusionTexture`. A normal texture follows the tangents of the mesh when the mesh has them, and otherwise the directions in which its texture coordinates grow, so a mesh made with `generateTangents` matches the tool that baked the texture exactly.

A lit material gives off light too: its `emissiveColor`, in sRGB, times its `emissiveStrength`, in candela per square meter, whatever lights reach it, as a screen, a lamp shade or lava does. The default emissive color is black, so a material gives off nothing until it asks.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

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

## How surfaces reflect light

A lit surface reflects each light of its view by the metallic and roughness model of glTF. The light that reaches a point of the surface is the intensity of the light times the cosine of the angle between the light and the normal of the surface, so a surface that faces a light takes all of it and a surface turned away takes none. The surface sends that light to the eye in two parts:

- The diffuse part scatters the base color into every direction alike. A metal has none, since a metal scatters nothing.
- The specular part reflects the light like a blurred mirror. Its strength follows the angle at which the eye sees the surface, which makes every surface shine more at grazing angles, and its spread follows the roughness, from a sharp small highlight to a wide soft one. A dielectric reflects about 4 percent of white, and a metal reflects its base color.

An ambient or hemisphere light comes from every side, as a sky of its colors around the surface whose radiance gives a surface that faces it the illuminance of the light. A surface scatters it into its diffuse part and reflects it in its specular part, so a metal under an ambient light reflects the color of that sky instead of going black, and a smooth floor under a hemisphere light mirrors its sky color while a wall mirrors the blend of sky and ground at its horizon. The reflection takes the share of the sky that the reflection of GGX sends to the eye from a table of its integral over the hemisphere that the engine embeds, by the roughness and the angle of the view, so a rough plastic reflects a few percent of the sky when it faces the eye and more at grazing angles. The [environment](environment.md) of a world or a camera adds its sky to these lights: its spherical harmonics to the diffuse part and the mip level of its reflection cube that matches the roughness to the specular part, through the same share. The diffuse part takes the light of the sky that the reflection leaves, so a surface never sends more light to the eye than reaches it. A surface takes no other light, so a side that no light reaches stays dark unless an ambient or hemisphere light fills it, and a shadow holds back only the light that casts it.

The textures of a lit material change the surface from point to point before the lights reach it: the metallic and roughness texture scales those two shares, the normal texture tilts the normal, and the occlusion texture darkens the light of the ambient and hemisphere lights, which come from every side, its reflection by the narrower share that a smooth surface mirrors the sky from, while the direct light of the other lights keeps its strength. The emission of the material adds to the light the surface sends to the eye.

Each texture of a material reads the texture coordinates of the mesh through its transform, `baseColorTransform`, `metallicRoughnessTransform`, `normalTransform`, `occlusionTransform` and `emissiveTransform`, which names the set of texture coordinates it reads and the offset, rotation and scale of the texture transform of glTF, so one image repeats across a floor or a decal reads the second texture coordinates of a mesh. A normal texture that the transform turns or mirrors turns its normals back with it, so its bumps keep their direction. A texture that reads the second texture coordinates reads `uv1` of the mesh, and a mesh without `uv1` fails at its first draw.

```lua
local tiles = graphics3d.newMaterial({
    baseColorTexture = tilesTexture,
    baseColorTransform = {scale = m.vec2(8, 8), rotation = math.pi / 4},
    occlusionTexture = bakedShadows,
    occlusionTransform = {texCoord = 1},
})
```

The reflection of GGX follows one bounce of the light between the microfacets of a surface, the tiny faces whose tilt the roughness gives, while a real rough surface bounces the light between them several times before it leaves. A metal of the highest roughness would lose two thirds of its light that way where the eye looks straight at it and look darker than it is. So every lit surface gives its reflection back the light that one bounce loses, by the share that a white surface loses at its roughness and the angle of the view, tinted by its reflectance, and a rough gold or a rough chrome keeps its brightness at every roughness.

What a surface that is no metal reflects, it no longer scatters. The share that its reflection takes grows with a smoother surface and toward a grazing view, and its diffuse light, the light under a scattering surface and the light that passes through it from behind keep the rest, the same rest under a sun, a lamp, a lit panel and the sky. So a white plastic never sends back more light than it gets. The toon and the hair models take their own shares of a lamp, since their flat shades and their strands are a style.

The occlusion of a point holds back the reflection of the sky only where a smooth surface mirrors the sky from the blocked directions, so a crack darkens the reflection of a rough surface as much as its diffuse light and the reflection of a mirror less. A normal texture can tilt the normal of a point so far that the reflection points under the surface of the mesh, where no light of the sky comes from, so the reflection fades as it dips under the horizon of the mesh, and the edge of a deep groove of a normal texture never glows with the sky.

The layers of a material add the extensions of materials of glTF over that model, as the [layers of materials](#layers-of-materials) explain.

A highlight narrower than a pixel would sparkle as a surface moves, along the creases of a normal texture or on the curve of a small shiny object. So each pixel widens the roughness of its surface by how much the normal turns across it, and a sharp highlight spreads over the pixel instead of flickering in and out of it.

The normals of a mesh tell each point which way it faces, and the renderer turns them by the matrix of the instance, so a mesh scaled more on one axis keeps the right normals. A lit mesh without normals takes the normal of each face, so its faces look flat, as the sides of a crystal do. The back face of a surface drawn from both sides faces the other way, and shows the relief of its normal, detail and bump maps from behind, where a bump of the front is a dent, as glTF asks.

### Models of a material

The `model` of a material picks how light reaches its surface. The model `'lit'`, the default, is the full one of the sections above, and the others answer other needs with the same options, so a material changes its model alone:

| Model | What it shows |
| --- | --- |
| `'lit'` | The metallic and roughness model of glTF with its layers and the reflection of the sky. |
| `'lambert'` | A matte surface: the base color under every light, its shadows and the light of the sky from every side, without a highlight. |
| `'blinnPhong'` | The matte surface with one highlight for each light, as sharp as `roughness` is low and tinted by the base color as far as `metallic` goes. The metallic and roughness texture then works as a map of the highlight, its strength in the blue channel and its spread in the green one. |
| `'toon'` | The light in flat shades, in `toonBands` bands or in the shades of `toonRampMap`, with one hard highlight. |
| `'hair'` | Two highlights across the strands of the mesh, a white one and one in the color of the hair, over a diffuse light that wraps past the edge of the light. |
| `'shadowOnly'` | Nothing but the shadows that fall on the surface. |
| `'unlit'` | The color as it is. |
| `'matcap'` | The picture of a lit ball, `matcapTexture`, times the base color, where the ball faces the camera as the surface does. |
| `'normal'` | The normal in the world as a color, from 0 for -1 to 1 for 1 along each axis. |
| `'depth'` | The distance along the camera, white up to `rangeStart` meters and black from `rangeEnd` on. |
| `'distance'` | The distance from the camera itself in the same shades. |

The models `'lambert'` and `'blinnPhong'` cost a fraction of the lit one, for modest phones, crowds and things far from the camera. They leave out the layers, the transmission and the reflection of the sky, and a metal keeps its base color as a matte one, so it never turns black without a sky. The models `'toon'` and `'hair'` take the maps and layers of the lit one and draw through the same variants, which the feature `materialExtensions` keeps, as does `'shadowOnly'`.

```lua
local graphics3d = require('haylen.graphics3d')

local far = graphics3d.newMaterial({model = 'lambert', baseColorTexture = rockColor})
local plastic = graphics3d.newMaterial({model = 'blinnPhong', baseColor = {0.1, 0.4, 0.8, 1}, roughness = 0.3})
local hero = graphics3d.newMaterial({model = 'toon', baseColor = {0.95, 0.5, 0.2, 1}, toonBands = 3, toonSoftness = 0.05})
local mane = graphics3d.newMaterial({model = 'hair', baseColor = {0.35, 0.18, 0.08, 1}, roughness = 0.4, hairShift = 0.1})
local clay = graphics3d.newMaterial({model = 'matcap', matcapTexture = clayBall})
local fog = graphics3d.newMaterial({model = 'depth', rangeStart = 2, rangeEnd = 40, toneMapped = false})
```

The bands of a toon go from dark, next to the side turned away from the light, to its full light, and 1 band lights the whole side that faces it. The edges between them soften over `toonSoftness` of a band, 0 for a hard cut. The layer of `toonRampMap` in the map texture replaces the bands with a row of shades in sRGB, from the side turned away from a light at its left to the side that faces it at its right, so shadows turn blue or skin stays warm:

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')

local shades = graphics3d.newMapTexture({graphics.decodeImage(assets.bytes('textures/skin-ramp.png'))})
local skin = graphics3d.newMaterial({model = 'toon', mapTexture = shades, toonRampMap = {layer = 1}})
```

The strands of hair run along the tangents of the mesh, the direction in which the first texture coordinate grows, and `anisotropyRotation` turns them, so a mesh of hair needs texture coordinates. The option `hairShift` moves the two highlights apart along the normal.

A surface of the model `'shadowOnly'` is an invisible floor: whatever lies behind it shows through, darkened where a shadow falls, as under a chair that an [XR session](../xr/rendering.md) places in a real room or a character over a painted background. It takes the alpha mode `'blend'`, its base color is the color of the shadow and the alpha of that color its strength, and the light that reaches the point past the shadow, such as that of the sky, lightens it. It casts no shadow of its own.

```lua
local floor = graphics3d.newMaterial({model = 'shadowOnly', alphaMode = 'blend', baseColor = {0, 0, 0, 0.6}})
```

The models `'normal'`, `'depth'`, `'distance'` and `'matcap'` show a value in place of the lights, so they look the same in a world without any. A view maps them through its exposure and its tone mapping like any color, unless the material sets `toneMapped` to `false`, which shows their exact values. The feature `displayModels` of `graphics3d.features` keeps them and the environment mapping of unlit surfaces, and `simpleModels` keeps `'lambert'` and `'blinnPhong'`. All of these read the maps, the projection and the stochastic tiling of a material only on a mesh with normals and texture coordinates, and another mesh fails at its first draw with the sentence that says what it lacks.

A material with a [shader](surfaces.md) of its own shades in that shader, whose field `shading` picks the same models, so it takes only the models `'lit'` and `'unlit'`.

### Contours

A drawn character needs its lines. The option `contourWidth` of a material puts a line of ink around its surface and along every edge of it that stands before another part, so an arm keeps its line where it crosses the body and a nose keeps its line before a cheek:

```lua
local hero = graphics3d.newMaterial({model = 'toon', baseColor = {0.95, 0.5, 0.2, 1}, contourWidth = 0.015, contourColor = {0.14, 0.1, 0.2, 1}})
local badge = graphics3d.newMaterial({model = 'unlit', baseColor = {1, 0.8, 0.2, 1}, contourWidth = 2, contourUnit = 'points'})
```

The renderer draws the mesh once more in the color of the line, only its back faces, moved out along the normals of the mesh by the width. The surface hides the line everywhere but past its own edges, and the depth of the view hides it behind whatever stands in front, as it hides any surface. The line takes the skin, the morph targets and the mirrored copies of its mesh, no light changes its color and it casts no shadow. It costs one more draw for each run of copies of a mesh and no image of its own, so it suits modest phones too.

The width counts meters by default, the unit of the world. Such a line belongs to the character: it grows with the scale of the instance and thins as the character walks away, so a far face stays a face instead of filling with ink. A width from 0.5 to 2 centimeters reads well on a character of the size of a person. The unit `'points'` of the screen keeps one width at every distance, which suits a map, a diagram or a small prop that must stay readable.

The line needs a normal at each vertex. Where a mesh has hard edges, its faces keep a normal each, and faces that moved out apart would leave gaps in the line. So a static mesh joins the normals of the vertices that share a place when it is made, keeps them for its contours alone and shades with its own normals as before. Nobody has to weld or smooth a model for it. Models and [`newMeshAsync`](../lua-api/graphics3d.md#graphics3dnewmeshasyncoptions) join them away from the frame, and the option `contour = false` of a mesh spares them. An app that draws no contour leaves `contours` out of its [features of 3D](rendering.md#features-of-3d), and then no mesh and no model makes them. A dynamic mesh keeps none, and its line follows the normals that its updates bring, so give it normals that its vertices share.

The alpha of the vertex colors thins the line of an opaque surface, from the full width at 1 to none at 0, so an artist paints where the ink swells and where it fades. A masked or a hashed surface cuts its line where the alpha of its base color texture cuts the surface. Only the standard surface with the alpha mode `'opaque'`, `'mask'` or `'hashed'` takes a contour, without transmission, overlay or displacement map, and another material raises the sentence that says so. The [outline](rendering.md#outlines) of an instance is a different tool: a mark of constant width around the whole silhouette of one instance, such as a selection.

### Wireframes

A wireframe shows how a model is made, as a hologram, a scan or a debug view does. The option `wireframeWidth` of a material draws smooth lines along the edges of the triangles of its mesh, as wide in points of the screen at every distance. The lines find the edges by the barycentric coordinates of the mesh, so the mesh takes them first:

```lua
local graphics3d = require('haylen.graphics3d')

local ball = graphics3d.meshTools.addBarycentrics(graphics3d.primitives.icosphere({radius = 0.6}))
local mesh = graphics3d.newMesh(ball)
local studied = graphics3d.newMaterial({baseColor = {0.9, 0.9, 0.95, 1}, wireframeWidth = 1.5, wireframeColor = {0.1, 0.2, 0.4, 1}})
local hologram = graphics3d.newMaterial({wireframeWidth = 2, wireframeColor = {0.3, 0.9, 1, 0.8}, wireframeOnly = true})
```

A model takes the coordinates as it loads, with the option `barycentrics = true` of [`assets.load`](../lua-api/assets.md#asset-types) and of [`graphics3d.newModelAsync`](../lua-api/graphics3d.md#graphics3dnewmodelasyncbytes-options). A flat face of a box is two triangles, whose diagonal shows as a line too. The option `edgeAngle` leaves out the edges whose two faces meet at less than that angle in radians, so `edgeAngle = 0.1` shows a box as its twelve sides.

The lines lie over the surface, and `wireframeOnly = true` draws them alone, from both sides, so what lies behind the mesh shows between them. A surface that draws its lines alone casts no shadow. No light and no tint of an instance changes the color of the lines, whose alpha blends them, and they fade with the [fade](#distance-fade) of the surface. They follow the skin, the morph targets and the mirrored copies of the mesh, and cost one more blended draw. The coordinates take 4 bytes for each vertex, and a mesh splits some of its vertices for them.

A wireframe shows every triangle, also the parts that an alpha mask cuts out of the surface. Only the standard surface without a displacement map takes one, and a surface shader draws lines of its own, as [edges of the triangles](surfaces.md#edges-of-the-triangles) shows. An app that draws no wireframe leaves `wireframes` out of its [features of 3D](rendering.md#features-of-3d), and then no mesh and no model keeps the coordinates. The test `M3D-007` of the [test project](../../samples/tests/README.md) draws a knot, a box and a globe with their lines.

### Environment mapping

An unlit surface and the models `'lambert'` and `'blinnPhong'` reflect no sky by themselves. The option `environmentMapping` lays the sky of the view, or that of the `reflectionEnvironment` of the material, on their color: `'reflection'` along the mirrored view, as on chrome or a polished floor, and `'refraction'` along the view bent by `ior`, as through a glass ball. The option `environmentBlend` multiplies the color with that sky by `'multiply'`, mixes the two by `'mix'` or adds the sky by `'add'`, each as far as `environmentStrength` goes, and `roughness` blurs the sky. A view without an environment leaves the color as it is.

```lua
local chrome = graphics3d.newMaterial({model = 'unlit', baseColor = {0.9, 0.9, 0.95, 1}, roughness = 0, environmentMapping = 'reflection'})
local varnish = graphics3d.newMaterial({model = 'lambert', baseColor = {0.5, 0.1, 0.1, 1}, roughness = 0.1, environmentMapping = 'reflection', environmentBlend = 'add', environmentStrength = 0.2})
local marble = graphics3d.newMaterial({model = 'unlit', ior = 1.5, roughness = 0, environmentMapping = 'refraction'})
```

### Layers of materials

A lit material takes layers over the metallic and roughness model, the extensions of materials of glTF that real surfaces need, each with the properties of [`Material3D`](../lua-api/graphics3d.md#material3d) of its name:

| Layer | Properties | What it shows |
| --- | --- | --- |
| Specular | `specular`, `specularColor` | The strength and the tint of the reflection of a dielectric, such as the colored sheen of fabric dyes or a dull rubber that reflects less than 4 percent. |
| Clear coat | `clearcoat`, `clearcoatRoughness`, `clearcoatNormalScale` | A clear varnish with a reflection of its own over the surface, which dims what lies under it where it reflects most, as car paint, lacquered wood and a coated carbon fiber show. |
| Sheen | `sheenColor`, `sheenRoughness` | The glow of the fibers of cloth at grazing angles, as velvet, satin and dust show. |
| Thin film | `iridescence`, `iridescenceIor`, `iridescenceThicknessMinimum`, `iridescenceThicknessMaximum` | The colors that a film of a few hundred nanometers shows as the angle changes, as a soap bubble, an oil slick or anodized titanium shows. |
| Anisotropy | `anisotropy`, `anisotropyRotation` | A highlight stretched along the tangents of the mesh, as brushed metal, hair and a vinyl record show. |
| Diffuse transmission | `diffuseTransmission`, `diffuseTransmissionColor` | The light that reaches the back of a thin surface passing through as a diffuse glow, from every type of light and from the sky, as a leaf, paper or a lampshade shows. |
| Transmission scatter | `transmissionScatter`, `transmissionScatterColor`, `transmissionScatterAnisotropy` | A share of the transmission that scatters into diffuse light of its color instead of passing straight, sent back toward the light, through the surface or half each way by its anisotropy, so frosted glass blurs what lies behind it into a glow and a thin sheet of wax or paper glows where a lamp shines behind it. A volume lights its scatter as a thin wall does. |
| Flakes | `flakes`, `flakeDensity`, `flakeTilt`, `flakeRoughness`, `flakeColor` | Flecks of metal in the base, each tilted on its own, which sparkle one by one near the eye and blend into a metal of their share far away, as metallic paint shows. |
| Subsurface | `subsurface`, `subsurfaceColor`, `subsurfaceRadius`, `subsurfaceRadiusScale`, `subsurfaceAnisotropy` | The light that enters a surface, wanders under it and leaves elsewhere, which softens the edge between light and shadow by the curve of the surface and lets the light of a lamp behind a thin part show through, as skin, wax, marble, jade, milk and leaves show. |
| Retroreflection | `retroreflection` | The reflection of the base sent back toward the light it comes from, so a lamp beside the eye lights the surface brightly, as road signs, safety vests and the eyes of a cat show, while the clear coat, the sheen and the light that passes through reflect as before. |
| Dispersion | `dispersion` | The spread of the index of refraction of a transmissive volume over the colors, so the view behind the edges of a gem or a prism splits into a rainbow. |

The maps of the material lie in one texture array of the material, its `mapTexture`, one layer each, so a material with every map binds one texture and the lit surface stays within the 16 textures that WebGL2 gives a fragment stage. [`graphics3d.newMapTexture`](../lua-api/graphics3d.md#graphics3dnewmaptextureimages) makes that array from images of any sizes, which it stretches to the largest one. Each map is a table that names its layer, the fields of a texture transform and its wraps, and scales its value by the channel that glTF names: the red of `clearcoatMap`, the green of `clearcoatRoughnessMap`, the colors of `clearcoatNormalMap`, the colors of `sheenColorMap` and the alpha of `sheenRoughnessMap`, the alpha of `specularMap` and the colors of `specularColorMap`, the red of `iridescenceMap` and the green of `iridescenceThicknessMap`, which picks the thickness from the minimum to the maximum, the red and green of the direction of `anisotropyMap` with the strength in its blue, the alpha of `diffuseTransmissionMap` with the colors of `diffuseTransmissionColorMap`, the red of `subsurfaceMap` with the colors of `subsurfaceColorMap`, the red of `transmissionMap`, which scales `transmission`, the green of `thicknessMap`, which scales `thickness`, the red of `retroreflectionMap`, which scales `retroreflection`, the alpha of `transmissionScatterMap` with the colors of `transmissionScatterColorMap`, and the maps of [relief, details and baked light](#relief-details-and-baked-light). A map reads the texture coordinates as a texture of the material does. The normals of `clearcoatNormalMap` and `detailNormalMap` and the direction of `anisotropyMap` turn back with their transform, as those of a normal texture do.

```lua
local graphics3d = require('haylen.graphics3d')

local paint = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.04, b = 0.06, a = 1}, metallic = 0.2, roughness = 0.45, clearcoat = 1, clearcoatRoughness = 0.03, flakes = 0.35, flakeColor = {r = 1, g = 0.75, b = 0.7, a = 1}})
local velvet = graphics3d.newMaterial({baseColor = {r = 0.2, g = 0.02, b = 0.1, a = 1}, roughness = 0.9, sheenColor = {r = 1, g = 0.5, b = 0.8, a = 1}, sheenRoughness = 0.4})
local bubble = graphics3d.newMaterial({transmission = 1, roughness = 0, iridescence = 1, iridescenceThicknessMinimum = 250, iridescenceThicknessMaximum = 650})
local brushed = graphics3d.newMaterial({metallic = 1, roughness = 0.35, anisotropy = 0.8})
local gem = graphics3d.newMaterial({transmission = 1, ior = 2.4, roughness = 0, refraction = 'sphere', thickness = 0.02, dispersion = 0.5})
local skin = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.62, b = 0.52, a = 1}, roughness = 0.5, subsurface = 1, subsurfaceColor = {r = 1, g = 0.7, b = 0.6, a = 1}, subsurfaceRadius = 0.004, thickness = 0.01})
```

The subsurface takes its share of the diffuse part of the surface, and the light under it takes the base color times `subsurfaceColor`. Three effects come from it. The light wraps past the edge between light and shadow by as much as the radius spans of the curve of the surface, so a nose or a finger shows a soft red edge while a flat wall shows plain diffuse light. The radius of each color is `subsurfaceRadius` in meters times its channel of `subsurfaceRadiusScale`, which is linear and starts at red 1, green 0.5 and blue 0.25, so red light wanders farthest, as it does under skin. The light of a lamp behind the surface passes through it toward the eye and fades over the radius of each color across the distance it crosses, and `subsurfaceAnisotropy`, from -1 to 1 without either end, turns it toward the eye for light that goes on, as a leaf does in the sun, or away for light that turns back. That distance is the `thickness` of the material, scaled by the instance, or the distance through the casters in front of the point that the shadows of a light that casts them measure, whichever is larger, so an ear glows red in front of a lamp while the light of a lamp behind a head stops in the head. The light of a lamp without shadows behind a surface crosses only the thickness of its material, and the light of a rectangle or disk light scatters under the surface without wrapping past the edge and passes through that thickness evenly to every side. What passes through leaves the front, so a surface never sends out more light than it gets: a thin sheet with a `thickness` of 0 sends half of the light to each side, while a body much thicker than its radius keeps all of it in front. Give skin and other solid bodies their `thickness`, or their lit side shows darker.

The layers draw through variants of their own, which only the materials that hold a layer, a map texture, flakes, subsurface scattering, a projection or stochastic tiling pay for and which the feature `materialExtensions` of `graphics3d.features` keeps, so an app without layered materials carries none of them. Those variants also draw the shadows, the depth, the outlines and the unlit surfaces of such a material, so an alpha map, a projection or a relief cuts its shadows and its depth where it cuts its color. A displacement map draws through variants of its own beside them, which the feature `materialDisplacement` keeps. The dispersion takes no variant of its own and reads in the variants of transmission. The [surface shaders guide](surfaces.md) shows how a surface shader gives the same layers.

### Textures along the world

A texture that repeats along the texture coordinates of a mesh stretches where those coordinates stretch, as on the steep side of a terrain or a rock, and shows its grid where it repeats over a large floor. Two options of a material read its five textures, the base color, the metallic and roughness, the normal, the occlusion and the emissive texture, another way:

- The `projection` `'world'` projects each texture on the three planes that face the axes of the world, `projectionScale` times in each meter, and blends the three by how squarely the surface faces each plane, so a cliff, a cave and a wall show texels of one size without texture coordinates that fit them. The blend narrows as `projectionSharpness` grows from 1. The projection `'object'` does the same along the axes of the mesh, so the texture moves and turns with the instance, as on a crate that falls. An image on a wall stands with its top up, seen from outside and never mirrored, and on a floor its top points toward negative `z` and its right toward positive `x`, seen from above. The back of a double-sided sheet shows the image of its front from behind, so a hole goes through. The default `'uv'` reads the texture coordinates of the mesh.
- The option `stochasticTiling` reads each texture three times, shifted at random over a grid of triangles about one repeat wide, and blends the three toward the nearest corner, so a texture that repeats a hundred times over a field shows no grid. Every read takes the mip level of the plain coordinates, so the shifts never blur or sharpen the texture.

The textures along the world stay where they are when the [origin of the world](world-cells.md) moves, with the random shifts of stochastic tiling. The renderer counts their meters without whole kilometers, so give each texture a `projectionScale` times the scale of its transform with up to three decimals, such as 0.5, 1.25 or 0.125. A texture of another scale, or one that its transform turns by another angle than a quarter turn, jumps where the origin crosses a whole kilometer and nowhere else.

Both work together, and the transform of each texture turns, scales and offsets the coordinates of each plane as it turns texture coordinates. A normal texture tilts the normal of each plane in the frame of that plane on the surface, so the bumps of every plane keep their direction. A projection draws on any mesh, so a mesh without texture coordinates, such as a terrain or a rock that a tool generates, takes its textures along the world or along itself, and a lit material on such a mesh reads all five textures, with a white one for each it lacks, so its programs stay few. Stochastic tiling without a projection reads the texture coordinates, so on a mesh without them it fails at its first draw with a sentence that says so, as the maps and the flakes of a material do, which always read the texture coordinates. A projection reads three times and stochastic tiling three times again, nine reads for both, so they cost more than the plain coordinates on a modest GPU and belong on the surfaces that show the difference.

```lua
local rock = graphics3d.newMaterial({
    baseColorTexture = rockColor,
    normalTexture = rockNormal,
    projection = 'world',
    projectionScale = 0.5,
    projectionSharpness = 6,
    stochasticTiling = true,
})
```

### Relief, details and baked light

Nine maps of the map texture of a material change its surface, each with the properties that scale it. Only `displacementMap` moves the geometry, and the others change what the surface shows without more of it:

| Map | Property | What it does |
| --- | --- | --- |
| `alphaMap` | None | Scales the alpha of the surface by its red, so the alpha of a leaf or a fence cuts its shape apart from the colors of the base color texture. |
| `heightMap` | `heightScale` | Raises the surface by its red, white the highest, down to `heightScale` in units of the texture coordinates where the map is black, through parallax occlusion: each pixel steps along the view under the surface until it meets the height of the map, and every texture and map that reads the same texture coordinates shows that point, so the bricks of a wall and the stones of a path stand out and hide one another at grazing angles while the shape, the depth and the shadows stay those of the mesh. Grazing views take more steps, up to 32. |
| `bumpMap` | `bumpScale` | Tilts the normals along the slope of its red, white the highest, whose full range spans `bumpScale` meters, 0.01 by default, so a gray image gives scratches, pores and embossed letters without tangents. A negative scale turns the bumps into dents. |
| `displacementMap` | `displacementScale`, `displacementBias` | Moves each vertex along its normal by its red times `displacementScale` plus `displacementBias`, both in meters, so the outline, the depth, the shadows and the motion of the surface show the relief, as [displaced surfaces](#displaced-surfaces) explains. |
| `detailColorMap` | None | Brightens or darkens the base color by its colors around a middle gray of 0.5 in sRGB, which leaves the base as it is, usually repeated many times through its transform, as the fibers of cloth and the grain of wood show close up. |
| `detailNormalMap` | `detailNormalScale` | Lays its normals, with their tilt scaled, over the normals of the surface, so the pores of skin follow the shape that the normal texture gives the face. |
| `lightMap` | `lightMapRange`, `lightMapMaxLod` | Holds the light that reaches the surface from every side, baked ahead as RGBM: its color times the fourth power of its alpha times `lightMapRange`, in linear light, which takes the place of the light of the ambient and hemisphere lights, darkened by the occlusion as that light is. The reflection of the sky and the direct light of the other lights stay as they are. A light map usually reads the second texture coordinates of the mesh, which a baked scene gives every surface. The image comes from `haylen app bake lightmaps` or from `meshTools.encodeLightmap`. A light map of another tool usually holds other numbers, so turn it into light first and encode it with `encodeLightmap`, or the surface looks too dark. The [lightmaps guide](lightmaps.md) explains how to bake one and how many copies share it. |
| `lightMapDirection` | `lightMapBicubic` | Turns the light of `lightMap` by the normal, bump and detail maps of the material: the colors, from -1 to 1 as in a normal texture, hold the mean direction that the light comes from along the texture coordinates of the light map, up them and along the normal of the mesh, and the length of that direction, from 0 to 1, how much of the light agrees on it. With `lightMapBicubic` the light map, its directions and the shadow mask blend their texels by a cubic curve, which hides the steps of large texels for four reads each. The bake writes it with `--directional`, as [normal maps in baked light](lightmaps.md#normal-maps-in-baked-light) shows. |
| `shadowMask` | None | Holds the baked shadows of [mixed lights](lightmaps.md#mixed-lights): each of its four channels the share of its light that the light of that channel keeps, which the option `shadowMask` of a light names. |

```lua
local wall = graphics3d.newMaterial({
    baseColorTexture = bricks,
    mapTexture = graphics3d.newMapTexture({brickHeights, plasterGrain, bakedLight}),
    heightMap = {layer = 1},
    heightScale = 0.04,
    detailNormalMap = {layer = 2, scale = m.vec2(12, 12)},
    lightMap = {layer = 3, texCoord = 1},
})
```

A mesh can also move its vertices by a height image ahead of time with [`data:displace`](../lua-api/graphics3d.md#datadisplaceimage-options), which changes its shape, its silhouette and its shadows, as the [meshes guide](meshes.md#displacement) explains.

The test `M3D-005` of the [test project](../../samples/tests/README.md) turns the height map, the bump maps, the detail maps and the light map of a small courtyard on and off, and bakes that light map from Lua.

### Displaced surfaces

A `displacementMap` moves the vertices of the mesh on the GPU each time they draw, so one mesh takes the relief of any material and a tween of `displacementScale` raises it while the app runs:

```lua
local rock = graphics3d.newMaterial({
    baseColorTexture = stone,
    mapTexture = graphics3d.newMapTexture({stoneHeights}),
    displacementMap = {layer = 1},
    displacementScale = 0.15,
    displacementBias = -0.075,
    bumpMap = {layer = 1},
    bumpScale = 0.15,
})
```

- The relief is as fine as the mesh, since the map moves vertices and adds none, so a wall of two triangles stays flat. Give the mesh enough vertices, such as a plane with many segments, and the normals that the map moves them along.
- The heights are in meters of the mesh and grow with the scale of the instance. A bias of minus half the scale moves the surface in and out by the same distance.
- The light keeps the normals of the mesh. Name the same layer in `bumpMap` with the same scale, or give the surface a normal texture, so the light follows the relief.
- The vertices leave the bounds of the mesh by up to the scale and the bias, and the renderer leaves out what lies outside a view by those bounds. Widen them with [`mesh:setBounds`](../lua-api/graphics3d.md#meshsetboundsbox) where the relief is large beside the mesh.
- Two faces that meet at a hard edge hold a vertex each with a normal of its own, so a displacement pulls them apart. Displace meshes with smooth normals, or keep the map black along such edges with a bias of 0.

### Normals in the space of the mesh

A normal texture usually holds its normals in tangent space, relative to the surface. A texture baked in object space holds them along the axes of the mesh instead, which needs no tangents and shows no seam where the texture coordinates split. Set `normalSpace` to `'object'` for such a texture. It turns with the instance, the skin and the scale of the mesh, fits only the mesh it was baked from, ignores `normalScale` and takes no projection.

### Materials in the type registry

The 3D graphics plugin registers `Material3D` in the [type registry](../core/types.md) of the engine as it starts, with the options that a person tunes: the numbers, colors, enums and switches of the surface, its emission, its alpha, its projection, its transmission and its layers. Each property carries the default of a new material, its group, such as `Surface`, `Transmission` or `Clear coat`, a hint, the range of a share from 0 to 1 and its unit, such as `meters` for a thickness or `candela per square meter` for the emissive strength. A write goes through the checks of the material, so a tool never sets a value that the material refuses, and tweens animate its numbers and colors by name. The textures, the map texture with its maps, the transforms of the textures and the shader are what the material holds, which the API sets. A script reads the same description with [`types.describe('Material3D')`](../lua-api/types.md#typesdescribename), and C++ changes one option with `getOption` and `setOption`:

```cpp
#include "haylen/3d/graphics/Material3D.hpp"

using haylen::graphics3d::Material3D;

Material3D paint = Material3D::create();
paint.setOption<&Material3D::Options::clearcoat>(1.0F);
const float roughness = paint.getOption<&Material3D::Options::roughness>();
```

### Material files

A `.material3d` file describes a material outside the code, as a JSON object whose keys are the options of [`graphics3d.newMaterial`](../lua-api/graphics3d.md#graphics3dnewmaterialoptions) with the same names and values. Colors are texts such as `"#FF8000"`, vectors are lists of numbers, and the transforms of the textures, the maps, `blendEquation`, `colorWrite`, `stencil` and each plane of the list `clipPlanes`, such as `{"normal": [0, 1, 0], "distance": 1.5}`, are objects with the fields they take in Lua. A texture is the path of an image in the package, or an object with its `path` and the options of a [texture load](../lua-api/assets.md#asset-types), such as `filter`. The metallic and roughness, normal and occlusion textures hold values instead of colors, so they load with the color space `linear` unless the object names another. The `mapTexture` is a list of the paths of its images, one for each layer in order, and the layer of a map counts them from 1. The `shader` is the path of a surface or raw shader, and the file then takes `values`, the uniforms of the shader by name with a number, a list of numbers or a color text, and `textures`, the textures of the shader by name. The `preset` names a [ready material](#ready-materials) in place of a `shader`, whose options the file changes and whose shader takes the same `values` and `textures`. The `clipCap` of a file is `true` or `false`, or left out for the caps of the clip groups, since a cap of another material is set in code. Only the reflection environment stays out of a file, since a script makes the environment it gives a material.

```json
{
    "baseColor": "#C08040",
    "roughness": 0.6,
    "baseColorTexture": "textures/crate.png",
    "normalTexture": {"path": "textures/crate-normal.png", "filter": "linear"},
    "baseColorTransform": {"scale": [2, 2]},
    "shader": "shaders/rust.shader",
    "values": {"rust_amount": 0.4, "rust_color": "#7A3B1C"},
    "textures": {"rust_noise": "textures/noise.png"}
}
```

The asset `material3d` reads the file on a worker, loads its textures, images and shader as assets of their own and makes the material on the frame thread, so every load of the file shares one material. A mistake names the file and the key, such as `The key "blend" of "materials/crate.material3d" needs "normal", "additive", "subtractive", "multiply", "premultiplied" or "custom", not "glow".`, and an option or a value that no material takes names the file before the reason. In development, a saved file changes the material in place, so every surface that draws it shows the new file from the next frame, and a file that does not read keeps the material as it was while the terminal of `haylen app run` shows why.

```lua
local assets = require('haylen.assets')

local crate = assets.load('materials/crate.material3d')
world:add({mesh = box, materials = {crate}})
crate.roughness = 0.8
```

### Material graphs

A `.materialgraph` file builds the look of a material from nodes and links in place of code, and compiles into a surface shader that the option `shader` takes. The [material graphs guide](material-graphs.md) explains the file and how an editor inside an app builds and saves one.

## Ready materials

The engine brings materials that are ready to use. The option `preset` of [`graphics3d.newMaterial`](../lua-api/graphics3d.md#graphics3dnewmaterialoptions) names one, and the material starts with the options of the preset, its surface shader and the values of that shader. The table `values` changes the values of the shader by name, as [`material:set`](../lua-api/graphics3d.md#materialsetname-value) does later. The other options of the table change how the material draws, such as `alphaMode`, `doubleSided` and `renderOrder`.

A preset with a surface shader takes its color, its texture, its roughness, its metallic share and its light from its values, never from options such as `baseColor` and `roughness`. The material refuses such an option with a sentence that names the value to set, such as `surface_color`. A preset of the standard surface, such as `'ice'`, takes every option.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local wall = graphics3d.newMaterial({preset = 'brick', values = {pattern_size = m.vec3(0.3, 0.1, 0.3)}})
local ghost = graphics3d.newMaterial({preset = 'dissolve', values = {dissolve_amount = 0}})

function Scene:update(dt)
    ghost:set('dissolve_amount', math.min(1, ghost:get('dissolve_amount') + dt * 0.5))
end
```

| Preset | What it shows | What draws it |
| --- | --- | --- |
| `'brick'` | A wall of bricks with joints of mortar, on whatever plane each face turns to. | The surface `effects` |
| `'checker'` | Cells of two colors, which turn into their mean far away instead of into false lines. | The surface `effects` |
| `'colorMap'` | The colors of measured data, such as heat or height, without light. | The surface `effects`, unlit |
| `'cut'` | A surface that ends at a plane and shows the color of its inside. | The surface `effects`, masked |
| `'dissolve'` | A surface that burns away along a noise with a glowing edge. | The surface `effects`, masked |
| `'flakedPaint'` | Car paint with flakes of metal under a clear coat. | The [layers](#layers-of-materials) of the standard surface |
| `'foliage'` | Grass, bushes and trees that bend in the wind, which [`graphics3d.setSceneWind`](../lua-api/graphics3d.md#graphics3dsetscenewindwind) sets and whose benders push the plants away. The four numbers of [`foliage_bend`](surfaces.md#foliage-and-wind) start with a bend height of 1 meter. | The surface `foliage`, masked |
| `'frostedGlass'` | Glass that blurs what lies behind it. | The [transmission](#transmission-and-refraction) of the standard surface |
| `'hologram'` | A figure of light with scan lines, a bright rim and bands that jump to the side. | The surface `energy`, blended |
| `'ice'` | Clear ice that colors the light more the thicker it is. | The [transmission](#transmission-and-refraction) of the standard surface |
| `'lava'` | A dark crust with cracks that glow and flow. | The surface `effects` |
| `'marble'` | Polished stone with veins. | The surface `effects` |
| `'seeThrough'` | A wall that opens around what the camera follows. | The surface `effects`, hashed |
| `'shield'` | A bubble of energy with a net of hexagons, which lights up where it is hit and where it meets the ground. | The surface `energy`, blended and soft |
| `'silhouette'` | A flat color that shows only where something else hides the mesh. | The standard surface with the [test of depth](#depth-of-transparent-surfaces) `'farther'` |
| `'water'` | Water with waves, foam and pushers. | The surface `water`, blended |
| `'wet'` | A surface in the rain, darker and smoother, with puddles. | The surface `effects` |
| `'wood'` | Rings and grain around the `y` axis of the mesh. | The surface `effects` |

A preset asks for the features of 3D that its look needs, and the presets of the surfaces `effects` and `energy` need `readyMaterials`. An app that leaves a feature out of [`graphics3d.features`](rendering.md#features-of-3d) hears the name of the missing one when such a material draws. A [material file](#material-files) names a preset with the key `preset`.

### Patterns and their colors

Every preset of the surface `effects` shares one shader, so each one takes all the values below. Colors are in linear light and sizes in meters. The base of the surface is `surface_color`, `surface_emission`, `surface_roughness`, `surface_metallic` and the texture `surface_texture`. The value `surface_texture_encoded` is 1 for a picture that loads as usual and 0 for a texture whose sampler decodes its sRGB values.

| Value | Meaning |
| --- | --- |
| `pattern_kind` | The pattern: 0 for none, 1 for the checker, 2 for wood, 3 for marble, 4 for bricks, 5 for lava and 6 for a color map. |
| `pattern_space` | Where the pattern lies: 0 for the space of the mesh, so it moves with the mesh, 1 for the world and 2 for the texture coordinates. |
| `pattern_first`, `pattern_second` | The two colors: the cells of the checker, the early and the late wood, the stone and its veins, the bricks and their mortar, or the crust and the light of its cracks. |
| `pattern_size` | The size of a cell, a brick or a ring along each axis. |
| `pattern_gap` | The width of the joints of bricks in meters, or the share of the marble and the lava that veins and cracks take. |
| `pattern_relief` | How far the pattern stands out of the surface. |
| `pattern_turbulence` | How far the rings of wood and the veins of marble bend. |
| `pattern_variation` | How much the bricks, the grain or the stone differ, from 0 to 1. |
| `pattern_speed`, `pattern_glow` | How fast the lava flows in meters per second and how bright its cracks are. |

A color map turns a number into a color, as charts of science do. The value `color_map` picks the map: 0 for a rainbow from blue to red, 1 for cool to warm, 2 for the glow of a black body and 3 for shades of gray. The value `color_map_source` says where the number comes from: 0 for the red channel of `surface_texture`, 1 for the first texture coordinate, 2 for the height in the space of the pattern and 3 for the first number of the [custom data](surfaces.md#custom-data-of-instances) of the instance. The value `color_map_range` holds the numbers of the two ends of the map, and `color_map_steps` above 0 splits it into that many flat colors.

```lua
-- The heat of each machine, in degrees, as its custom data.
local heat = graphics3d.newMaterial({preset = 'colorMap', values = {color_map = 2, color_map_source = 3, color_map_range = m.vec2(20, 90)}})
```

### Dissolve, cut and wet surfaces

These effects work on every preset of the surface `effects`, so a brick wall can burn away in the rain. Each one is off while its amount is 0. A dissolve and a cut need the alpha mode `'mask'` or `'hashed'`, which the presets `'dissolve'` and `'cut'` bring.

| Value | Meaning |
| --- | --- |
| `dissolve_amount` | How much is gone, from 0 for the whole surface to 1 for nothing. |
| `dissolve_size` | The size of the holes in meters. |
| `dissolve_edge_width`, `dissolve_edge_color` | The width of the glowing edge as a share of the noise, and its light. |
| `cut_plane` | The plane of the cut, its direction and its distance from the origin in meters. What lies past the plane along the direction is gone. |
| `cut_space` | 0 for a plane in the world and 1 for a plane in the space of the mesh. |
| `cut_inside_color` | The color of the back faces that the cut opens, whose alpha says how much of it shows. |
| `cut_edge_width`, `cut_edge_color` | The width in meters of a glowing band along the cut, 0 for none, and its light. |
| `wet_amount` | How wet the surface is, from 0 to 1. |
| `wet_puddles`, `wet_puddle_size` | How much of the ground the puddles cover, from 0 to 1, and their size in meters. |
| `wet_rain` | How many drops make rings on the puddles, from 0 to 1. |
| `wet_follows_weather` | 1 multiplies the three amounts by the weather of the scene. |

The weather is one collection of [parameters of the scene](surfaces.md#parameters-that-materials-share), so one call wets a whole town:

```lua
local street = graphics3d.newMaterial({preset = 'brick', values = {wet_amount = 1, wet_puddles = 0.7, wet_rain = 1, wet_follows_weather = 1}})

graphics3d.setParameters('weather', {weather_wetness = 0.8, weather_puddles = 0.5, weather_rain = 1})
```

### Seeing what a wall hides

A camera that follows a character loses it behind walls. The preset `'seeThrough'` opens each wall that stands between the camera and a point, in a circle whose size on the screen stays the same. The point belongs to the camera, so each view of a split screen opens its own walls. Every preset of the surface `effects` opens this way when its alpha mode is `'hashed'` or `'mask'`, and `see_through_feather` softens the edge, from 0 to 1.

```lua
local wall = graphics3d.newMaterial({preset = 'brick', alphaMode = 'hashed'})

function Scene:update(dt)
    local chest = self.player.worldPosition + m.vec3(0, 1, 0) -- The node of the character.
    camera:updateParameters('see_through', {see_through_target = {chest.x, chest.y, chest.z, 1.5}})
end
```

The last number is the radius of the opening in meters at the character, and 0 closes the walls. The shadows of the walls stay whole. The preset `'silhouette'` does the opposite: it leaves the walls closed and draws the hidden part of the character in one color. Give it to a second instance of the mesh. A character whose arms cover its body also shows those hidden parts, which the marks of the [stencil](rendering.md#stencil) keep out.

### Holograms and shields

The presets `'hologram'` and `'shield'` share the surface `energy`, which gives off light and takes none.

| Value | Meaning |
| --- | --- |
| `energy_color` | The color of the light with its strength in the alpha. |
| `energy_fill` | The share of the light that shows where the surface faces the camera. |
| `energy_rim`, `energy_rim_power` | The strength of the rim and how thin it is. |
| `energy_additive` | 1 adds the light to what lies behind, and 0 covers it. |
| `energy_flicker` | How much the light flickers, from 0 to 1. Keep it low, since strong flicker can hurt people. |
| `line_size`, `line_strength`, `line_speed` | The distance between two scan lines in meters, their strength and their speed in meters per second. |
| `jitter_distance`, `jitter_height`, `jitter_speed` | How far a band jumps in meters, the height of a band and how many times it may jump each second. |
| `net_size`, `net_strength` | The size of a hexagon in meters and the strength of the net. |
| `contact_width`, `contact_strength` | How far from other surfaces the light grows in meters, and how much, for a material with a `softDistance`. |
| `hit_color`, `hit_speed`, `hit_duration` | The light of a hit, the speed of its ring in meters per second and the seconds that it lasts. |

The function [`graphics3d.addShieldHit`](../lua-api/graphics3d.md#graphics3daddshieldhitmaterial-point-time) starts a ring at the point of a hit, in the space of the mesh, at the time of its world. A shield shows its last 8 hits.

```lua
local shield = graphics3d.newMaterial({preset = 'shield'})
local bubble = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1.5})), materials = {shield}})

function Scene:shotHit(point)
    graphics3d.addShieldHit(shield, point - ship.position, world.time)
end
```

### Ready materials from C++

The class `graphics3d::MaterialPresets3D` makes the material of a `Preset`. `ShieldHits3D::add` adds a hit, and a `Water3D` moves the [water](surfaces.md#water) of the preset `water`.

```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/core/Engine.hpp"

haylen::graphics3d::Material3D makeWall(haylen::core::Engine& engine) {
    using haylen::graphics3d::MaterialPresets3D;
    const haylen::graphics3d::Shaders3D& shaders = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
    haylen::graphics3d::Material3D wall = MaterialPresets3D::create(MaterialPresets3D::Preset::Brick, shaders);
    wall.set("wet_amount", 1.0F);
    return wall;
}
```

## Transparency

A surface shows what lies behind it in one of three ways, which its `alphaMode` picks. A masked surface cuts its alpha against `alphaCutoff`, as leaves and fences do. A hashed surface draws each point where its alpha passes a threshold of noise, so the share of its points that draws follows its alpha. A blended surface mixes its color with what lies behind it by its alpha, as glass and smoke do. Masked and hashed surfaces write their depth and draw in any order, so they cost no more than opaque ones, cast shadows and reach the effects of the screen. Blended surfaces sort from back to front, draw after the sky and cast the lighter [shadows of transparent surfaces](lighting.md#shadows-of-transparent-surfaces).

| Mode | Edges | Order | Best for |
| --- | --- | --- | --- |
| `'mask'` | Hard, smoothed by the samples of the view. | Any. | Leaves, fences, grass and cut cloth. |
| `'hashed'` | A grain of noise, which temporal antialiasing averages. | Any. | Hair, fur, fading leaves and objects that fade in or out among others. |
| `'blend'` | Smooth. | From back to front. | Glass, water, smoke and windows. |

### Alpha to coverage

A view with several samples in each pixel turns the alpha of a masked surface into the share of the samples of each pixel that it covers, which is alpha to coverage. The alpha is sharpened to a step one pixel wide at the cutoff, so the inside of the surface stays solid and only the pixels on its cut edge take a share. Each sample it covers takes its color and its depth, so the cut edge mixes with what lies behind it in any order, as the edges of triangles do. The [smooth edges](rendering.md#smooth-edges) section explains the samples.

### Hashed alpha

A hashed surface draws a point where its alpha reaches the noise there, so a surface of alpha 0.3 covers about 3 points of every 10, each fully, with its depth. In a view without temporal antialiasing, the noise stays on the surface, in grains about one pixel wide at every distance, so the pattern holds still on a still surface and moves with a moving one. In a view whose antialiasing gathers frames, such as `'temporal'`, the noise spreads evenly over the pixels of the screen and turns every frame over a cycle of 64 frames, in which every pixel meets each of 64 evenly spaced thresholds once. So every few pixels hold about the share of the alpha in every frame, and the 64 frames average into the alpha in every pixel, which a still view keeps once it gathered them. A hashed caster casts against the noise of the texels of the shadows instead, which spreads its thresholds evenly over every few texels, so the filter of the shadows gathers them into a shade of the share of the alpha. The noise turns every frame in a view whose antialiasing gathers frames, so the shadow of a still view gathers into a clean shade.

```lua
local hair = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.2, b = 0.1, a = 0.6}, alphaMode = 'hashed', doubleSided = true})
camera.antialiasing = 'temporal'
```

### Distance fade

A material fades its standard surface with the distance from the camera between `fadeStart` and `fadeEnd`, in meters. The surface is whole at the start and gone at the end, and its alpha falls evenly between them. A start below the end fades the surface as it goes away, as grass and small rocks far from the camera do before they stop drawing. A start past the end fades it as it comes near, as a wall or a branch between the camera and a character does. The fade lowers the alpha, so a material that fades takes the alpha mode `'hashed'`, which keeps its depth and its shadows and dithers the share of its points, or `'blend'`. A surface shader of a material of its own reads the distance from its camera itself, so only the standard surface takes the fade.

```lua
local grass = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.6, b = 0.2, a = 1}, alphaMode = 'hashed', fadeStart = 40, fadeEnd = 55})
local wall = graphics3d.newMaterial({alphaMode = 'hashed', fadeStart = 3, fadeEnd = 1})
```

### Depth of transparent surfaces

The `depthWrite` of a material says whether its surface writes its depth, which hides what draws after it behind it:

| Policy | What it does |
| --- | --- |
| `'auto'` | Every surface writes its depth but a blended one. This is the default. |
| `'always'` | The surface writes its depth, also when it blends, so blended surfaces behind it that draw later do not show through. |
| `'never'` | The surface writes no depth, also when it is opaque, so whatever draws after it covers it, as a backdrop does. |
| `'prepass'` | A blended surface draws its depth first and then its color only where that depth is its own, so only its nearest layer shows, as a solid object that fades out does. Other surfaces write their depth as with `'always'`. |

An object made of overlapping parts, such as a character, looks wrong when it fades as a plain blended surface, since its far parts show through its near ones. With `'prepass'`, it fades as one solid shape.

```lua
local ghost = graphics3d.newMaterial({baseColor = {r = 1, g = 1, b = 1, a = 0.4}, alphaMode = 'blend', depthWrite = 'prepass'})
```

### Weighted transparency

Sorting draws each blended surface over the ones behind it, which is exact for surfaces that lie one behind the other, but a single order cannot be right for surfaces that cross or interleave, such as the leaves of a bush of glass, a cloud of panes or a mesh whose triangles lie in front of each other in turns. A camera with `transparency = 'weighted'` draws those surfaces in any order instead, by weighted blended order-independent transparency. Each surface adds its light and its alpha, both weighed by its alpha and by its distance, into an image of half floats, and multiplies an image of the share of what lies behind that still shows by 1 minus its alpha. A last pass lays the weighted average of their light over the view, by the share they cover. Near surfaces weigh more than far ones, 1 over the sum of the square of the distance over 5 meters and the sixth power of the distance over 200 meters, so where several surfaces cover a pixel the near ones show most. The result needs no order and never pops as the camera moves, but it mixes surfaces of very different distances less sharply than sorting does, so a red pane right in front of a blue one shows some of the blue in its color.

```lua
local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), transparency = 'weighted'})
```

A blended surface that writes its depth, with `depthWrite` of `'always'` or `'prepass'`, keeps its place in the order and draws sorted before the weighted surfaces, and overlays draw after them. Weighted transparency costs two passes over the blended surfaces and one over the view, with two images of the size of the view. A device that draws or blends no images of half floats with the samples of the view draws the blended surfaces sorted, and the log says once why.

### Transmission and refraction

Glass, water, ice and gems let the light behind them through, bent and tinted, by the transmission of glTF. A lit material with `transmission` above 0 lets that share of the light behind it pass, in place of the light it scatters, tinted by its base color, so a clear glass has a transmission of 1 and a white or tinted base color, and keeps its reflections and highlights on top. Its `ior`, the index of refraction, 1.5 by default for glass, 1.33 for water and 2.4 for diamond, bends the light and also sets how much the surface reflects at a head-on view, 4 percent at 1.5, as it does for every lit material. Its roughness blurs what shows through it, as frosted glass does.

The `refraction` of the material says the shape of the volume that the light crosses, and its `thickness` in meters, which grows with the scale of its instance, says how deep that volume is:

| Refraction | Shape | What shows through |
| --- | --- | --- |
| `'thin'` | A wall with no depth, the default. | What lies behind, straight through, as a window, a bubble or a leaf shows it. The thickness does not matter. |
| `'sphere'` | A round body as wide as the thickness, touching the surface at each point. | What lies behind, turned over and shrunk like through a lens, as a glass ball, a drop or a marble shows it. The thickness is the width of the object. |
| `'planar'` | A flat slab as deep as the thickness. | What lies behind, shifted to the side but not turned, as a thick pane, a block of ice or the surface of water shows it. The thickness is the depth of the slab. |

A thickness of 0 makes every refraction thin, as the thin-walled surfaces of glTF are. Inside a sphere or a slab the light takes the `attenuationColor` after `attenuationDistance` meters, so thick parts of a tinted glass look darker than thin ones, while a thin wall keeps the color of the light.

```lua
local glass = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0.05})
local lattice = graphics3d.newMaterial({baseColorTexture = assets.load('textures/lattice.png'), transmission = 1, roughness = 0.1, alphaMode = 'mask', alphaCutoff = 0.5})
local marble = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0, refraction = 'sphere', thickness = 0.03})
local ice = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.95, b = 1, a = 1}, transmission = 1, ior = 1.31, roughness = 0.3, refraction = 'planar', thickness = 0.4, attenuationColor = {r = 0.6, g = 0.85, b = 1, a = 1}, attenuationDistance = 0.5})
```

A view with transmissive surfaces ends its pass after the opaque and masked surfaces and the sky, copies its light into an image with its smaller mip levels, and draws the transmissive surfaces over that copy, from back to front, before the blended ones. So a transmissive surface shows every opaque surface and the sky behind it, but not other transmissive or blended surfaces, which draw after the copy. The view also draws the thin G-buffer, whose depth tells each transmissive pixel how far the scene behind it lies: the search follows the light that leaves the volume across that depth until it meets a surface, which places the image behind a sphere or a slab where the rays through it land and shows an object behind the glass whole, up to its edge. The search takes at most 8 steps of the screen, and fewer where the glass bends the light by a few pixels, so a surface that lets the light through straight, as a thin wall does, pays for none. Where the light comes from outside the view, or from behind the camera, the surface shows the light of the sky of the ambient and hemisphere lights of the view, which fades in near the edges of the view as far as the surface bends the light, so a flat pane shows what lies behind it up to the last pixel. Where the volume shrinks what lies behind, as at the rim of a ball, the copy blurs as much as the image shrinks, so it never sparkles. A transmissive surface draws in the blended queue whatever its alpha mode, writes its depth unless its `depthWrite` or a blended alpha mode says otherwise, casts the [shadow of a transparent surface](lighting.md#shadows-of-transparent-surfaces), lighter and tinted by what it lets through, and stays out of the G-buffer of the effects of the screen, so the effects see what lies behind it. It takes any alpha mode: `'mask'` and `'hashed'` cut its surface first, so light passes through the points that stay and the holes show what lies behind them as it is, in the color, the depth and the shadow alike, as a lattice of stained glass or a leaf of ice needs. An unlit material transmits nothing.

Transmissive surfaces draw with programs of their own, which read the copy, the depth of the G-buffer, the shadows and the light of the screen of the view and every texture of their material, with stand-ins of one texel for what a view lacks, so these programs stay few and only the draws of transmissive surfaces pay for what they read. A device that samples no depth image it draws into, which the shadows and the depth that these programs read need, draws transmissive surfaces without the light behind them, and the log says once why.

### Two-sided transparency

A blended material with `doubleSided` draws its back faces first and then its front faces, so the far side of a closed shape, such as a glass ball or a bottle, lies under its near side in every frame, whatever the order of its triangles. A blended surface whose depth draws first draws its color once, since only its nearest layer shows.

That order takes two draws for each surface. A surface that never covers itself, such as a pane of glass, a poster or a ribbon that faces the camera, looks the same in one draw, so give its material `singlePass`. Sprites, texts, lines, points, trails and the particles without materials of their own already draw that way.

```lua
local graphics3d = require('haylen.graphics3d')

-- A flat pane shows both of its sides in one draw.
local pane = graphics3d.newMaterial({
    baseColor = {r = 0.6, g = 0.8, b = 0.9, a = 0.3},
    alphaMode = 'blend',
    doubleSided = true,
    singlePass = true,
})
```

## Cutting surfaces with planes

Clip planes cut a surface open, so a person sees inside it: the section of an engine, a building without its upper floors or a slice of a scanned bone. A material takes a list of [`Plane3D`](../lua-api/math.md#plane3d) values in `clipPlanes`, a [clip group](#clip-groups) takes one that cuts the objects that join it, and a [camera](cameras.md#clip-planes) takes one that cuts everything it sees. A plane keeps the points on its front side, where `normal:dot(p) >= distance`, and cuts what lies behind it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

-- The hull keeps what lies under 1.5 meters, and its inside shows through the opening.
local hull = graphics3d.newMaterial({
    baseColor = {r = 0.8, g = 0.3, b = 0.2, a = 1},
    doubleSided = true,
    clipPlanes = {m.plane3d(m.vec3(0, -1, 0), -1.5)},
    clipShadows = true,
})

-- A list that the material gives is a copy, so a change takes effect once the list is set again.
function Section:setHeight(height)
    hull.clipPlanes = {m.plane3d(m.vec3(0, -1, 0), -height)}
end
```

The `clipMode` says how several planes of one list work together:

| Mode | What it cuts | Best for |
| --- | --- | --- |
| `'union'` | A point that lies behind any of the planes, so only what lies in front of all of them stays. | A slice between two planes, or a box of six. |
| `'intersection'` | Only a point that lies behind all of the planes. | A corner or a quarter taken out of a model. |

The planes of the camera, of each clip group and of the material each cut by their own mode, and a point stays only where all of them keep it. Together they are at most 8 for a surface. A longer list raises an error when it is set, and a sum above 8 raises one at the first draw, whose sentence gives the count of each.

- The planes stand in the world, not in the space of the mesh, so a surface moves through them. A material that many instances share cuts all of them at the same planes. To cut a model that moves in its own space, set planes that moved with it: `m.plane3dFromPoint(normal, point)` makes one from a direction and a point of the world.
- The world of a material may move its [origin](world-cells.md#what-the-app-moves-itself). A material belongs to no world, so the app moves its planes in a listener of `originShifted`, each one through `event.offset:rebase(plane)`.
- A cut opens the mesh. Its back faces show through the opening only on a material with `doubleSided`, and a [cap](#caps) closes it with a solid face.
- The shadow of a surface stays whole, as the shadow of the object that the person opened, until `clipShadows` cuts it by the planes of the material too, as the [lighting guide](lighting.md#shadow-casting) explains.
- An instance that the planes cut away draws nothing, and one that they keep whole draws as if it had no planes. Only the instances that a plane crosses pay for the cut, as [what a view skips](performance.md#what-a-view-skips) explains.
- The [contour](#contours), the [wireframe](#wireframes) and the outline of a surface are cut with it. The material of a [pass](rendering.md#passes) that draws an instance once more takes planes of its own.
- A ray of `world:raycast`, of a tree of nodes or of a pointer passes the places that a clip group or a material cuts away, and those that the camera cuts away once the ray names it, as [picking](render-worlds.md#picking) explains.
- The clouds of splats take no planes.
- A cut draws through the programs of masked surfaces. An app that lists its [features of 3D](rendering.md#features-of-3d) lists `alphaMask`, and a surface shader that declares its own [variants](surfaces.md#variants) declares `mask`, except in a source with `coverage`, whose programs cut by themselves.

### Clip groups

A clip group cuts many objects together, whatever materials they wear, such as an engine that opens on a stand that stays whole. The function `world:addClipGroup` adds one to a [render world](render-worlds.md), and every instance, sprite, text, line, point, point cloud, panel, caption, emitter, particle system and trail that names it in `clipGroup` is cut by its planes. Moving the planes of the group moves the cut of all of them at once, and no material changes.

```lua
local m = require('haylen.math')

-- The engine opens where x is above 0, and its stand stays whole.
local section = world:addClipGroup({planes = {m.plane3d(m.vec3(-1, 0, 0), 0)}})
world:add({mesh = block, materials = {steel}, clipGroup = section})
world:add({mesh = piston, materials = {steel}, clipGroup = section})
world:add({mesh = stand, materials = {wood}})

function Workbench:setSection(x)
    section.planes = {m.plane3d(m.vec3(-1, 0, 0), -x)}
end
```

- The `mode` of a group cuts as the `clipMode` of a material does, and `shadows` cuts the shadows of its members too, as `clipShadows` does.
- The `cap` of a group is the material that closes the cuts through its members, as [caps](#caps) explain.
- A group whose `parent` is another group is cut by the planes of both, such as a drawer that opens inside a cabinet that is cut open itself. The planes of all the groups around an object count toward the 8.
- The planes stand in the world and move with its [origin](world-cells.md#what-the-app-moves-itself), so the app moves nothing.
- An instance that draws a cloud of [splats](rendering.md#gaussian-splats) stays whole in a group, as it does under the planes of a camera. Water, lights, decals and occluders join no group.

On nodes, the `clipGroup3d` component cuts everything that shows at its node and below it. Its planes stand in the space of the node, so the cut moves, turns and scales with the model. A plane is a `Vec4` with its normal in `x`, `y` and `z` and its distance from the node along the normal in `w`:

```lua
local model = tree:add({name = 'engine', position = m.vec3(0, 1, -4)})
local section = model:addComponent('clipGroup3d', {planes = {m.vec4(-1, 0, 0, 0)}, shadows = true})

-- The cut slides along the model, wherever the model stands.
section:set('planes', {m.vec4(-1, 0, 0, -0.2)})
```

A component below the node of another one is cut by the planes of both. The function `world:findClipGroup(node)` returns the group that cuts a node, which an object that the app adds to the world by itself can join too.

### Caps

A cut leaves a mesh hollow, like a shell. A cap closes the cut with a flat face on the plane, so the body reads as solid, such as the section of a cast block of metal. The `clipCap` of a material says what the face looks like:

| Value | What closes the cut |
| --- | --- |
| `nil` | The material in the `cap` of the nearest [clip group](#clip-groups) that has one, the default. Without such a group the inside of the mesh shows. |
| `false` | Nothing, in a group with a cap too, for a surface that has no inside, such as a fence, a leaf or a cloth. |
| `true` | The material itself, such as wood that is wood inside too. |
| A `Material3D` | Another material, such as the red face of the section of a drawing. |

```lua
local graphics3d = require('haylen.graphics3d')

-- The block shows its paint outside and a hatched face where the plane of the clip group `opened` cuts it.
local section = graphics3d.newMaterial({baseColorTexture = hatching, roughness = 0.9})
local paint = graphics3d.newMaterial({baseColor = '#2F6FB0', clipCap = section})
world:add({mesh = block, materials = {paint}, clipGroup = opened})
```

A clip group takes a material in its `cap`, which closes the cuts through every member whose own material leaves `clipCap` out. A member of a group without a cap takes the one of the nearest group around it. Some members have no inside that a cap could fill, so they stay open:

- A material with `clipCap = false`, which an app gives to flat or open meshes, such as leaves, a cloth, a [terrain](terrain.md) or the surface of a lake.
- Sprites, texts, captions, panels, lines, points, trails, impostors, a terrain component without a `material` and particles without materials of the app.
- A material without a `clipCap` whose `depthWrite` is `'never'`, such as a glow or a [volume](volumes.md).

```lua
-- The section of the garden closes the trunks of the trees and leaves their leaves as they are.
local leaves = graphics3d.newMaterial({baseColorTexture = foliage, alphaMode = 'mask', doubleSided = true, clipCap = false})
world:add({mesh = tree, materials = {bark, leaves}, clipGroup = garden})
```

On nodes, the property `cap` of the `clipGroup3d` component is the path of a [`.material3d` file](#material-files), and `graphics3d.setClipCap(component, material)` takes a material that the app made itself:

```lua
model:addComponent('clipGroup3d', {planes = {m.vec4(-1, 0, 0, 0)}, cap = 'materials/section.material3d'})
```

A group made in code takes the place of the body in its `frame`, so the pattern of its caps turns with the body, here the painted block of the first example and its group `opened`:

```lua
local engine = world:add({mesh = block, materials = {paint}, clipGroup = opened})

-- The cut engine turns on its stand, and so do the plane that cuts it and the hatching of its cap.
function Workbench:turn(angle)
    engine.transform = m.compose({0, 0, 0}, m.fromAxisAngle(m.up(), angle))
    opened.planes = {m.plane3d(engine.transform:applyVector({-1, 0, 0}), 0)}
    opened.frame = engine.transform
end
```

Every plane that cuts the body gets its cap, whether the camera, a clip group or the material holds the plane. In a `'union'` the cap of a plane ends where another plane cuts, and in an `'intersection'` it shows only where the other planes of the list cut too, so the faces of a corner that was taken out meet at its edges.

- The mesh has to be closed, with its front faces outside, as a box or a scanned bone without holes is. The renderer counts the faces that the eye passes to know where the body is solid, so a hole in the mesh lets the cap leak along the ray through the hole.
- A mesh of several materials is one body, besides the faces whose material has `clipCap = false`, which belong to no body. It takes the cap of the first of its materials that has one.
- The textures of a cap repeat once for each meter along the plane, whatever the size of the body, so the hatching of two parts that touch runs on across both. The `baseColorTransform` of the material changes the size of the pattern.
- The pattern stands still in the `frame` of the clip group whose plane is cut. The frame of a `clipGroup3d` component is its node, so the hatching stays on a model that moves and turns with its cut. A group made in code has its pattern in the world until the app gives it a frame, as above. The planes of a camera and of a material keep their pattern in the world, so it slides over a body that moves through them. The meters of a pattern count anew at every whole kilometer from the origin of its frame, which shows no seam while the scale of the `baseColorTransform` has at most three decimals.
- A cap is a flat face among the opaque surfaces, so its material is opaque and tone mapped, writes its depth, and has no transmission, `overlay`, `stencil`, `shells` or displacement map. A blended or masked material closes its cuts with another material.
- A cap keeps the tint, the layers and the `stencil` of its instance, so an effect that is masked by them, and an outline around the instance, take the face of the cut too.
- The cap follows the vertices that skins, morph targets, vertex animations and the surface shaders of opaque and masked materials move. A blended surface whose shader moves its vertices is closed as its mesh stands without the shader.
- Two draws close a cut, one that marks where the body is solid and the face itself, and a third one clears the marks where other planes cut the cap. A batch of copies takes the same draws as one copy. A cap shows only from the cut side of its plane, and costs nothing from the other side.
- The marks live in the [stencil](rendering.md#stencil) of the view, which the caps leave at 0, so the stencils of materials work beside them. A device without one draws no caps, which the kind `stencil` of [what a device draws with less](performance.md#what-a-device-draws-with-less) tells. A view whose `clear` keeps the stencil of an image starts from what the image holds.
- A pick of [`graphics3d.pickAsync`](render-worlds.md#picking-through-the-gpu) finds the instance at its cap, and so does a ray of `world:raycast` that comes from the cut side, whose hit says `cap = true`. The ray counts the faces of a pickable mesh behind the plane, in the pose of the instance, to know where the body is solid, which takes about as long as the ray itself.
- A cap receives light and shadows as any surface does, and the shadow of a cut body stays whole until something cuts it. So a cap stands in the shadow of the half that was cut away, and its face is dark in the sun. Set `shadows` of the clip group, or `clipShadows` of the material whose own planes cut, to `true` to cut that shadow too and let the light reach the cap. The planes of a camera cut no shadow at all.
- The renderer counts only the faces that the camera draws. Where the back of a cut body lies past the `farPlane` of the camera, the count misses that face, so the cap has a hole there or shows where the body is not solid. Keep the far plane behind the bodies that have caps.
- A cap casts no shadow, and the depth texture of a render target and the [vector images](rendering.md#vector-images) leave it out.

In C++, `Material3D::Options` holds `clipPlanes`, `clipMode`, `clipShadows` and `clipCap`, `RenderWorld3D::addClipGroup` takes the `ClipGroups3D::Options` of a group and returns its `ClipGroup3D` handle, `Graphics3DPlugin::findClipGroup` returns the group of a node, `ClipGroups3D::Options::cap` and `Graphics3DPlugin::setClipCap` take the material of the caps, `ClipGroups3D::Options::frame` takes the placement that their patterns stand still in, and `ClipPlanes3D` holds the modes and the limit.
