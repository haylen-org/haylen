# 🌅 3D environments

This guide covers the environment of a 3D world: the sky that lies around everything, the light that this sky gives every surface, its reflection in smooth and metal surfaces, and the background that a view shows behind its surfaces. The lights that stand in the world, such as a sun, a lamp or a spot, are the subject of the [lighting guide](lighting.md), the haze between the eye and the scene is that of the [fog guide](fog.md), and the [materials guide](materials.md#how-surfaces-reflect-light) shows how a surface adds every light up.

## What an environment is

An environment is the world around a scene, seen from far away. Think of a car in a showroom: the walls, the windows and the lamps of the room light the car from every side, and its paint mirrors them. An environment gives a 3D scene the same thing without a light for every window. It has four parts:

- The sky, where the light comes from: one color, a panorama, a cube, a gradient, the sky of an atmosphere that the sun of the world lights, the sky of a shader of the app or one of the skies that the engine makes.
- The ambient light, the soft light that reaches a surface from every side of the sky.
- The reflection, the sky that a surface mirrors, sharp on a mirror and blurred on rough plastic.
- The background, what a view shows behind its surfaces when its camera clears to the environment.

An environment is a value of the type `Environment3D` of `haylen.lighting3d`, which a render world or a camera takes. The camera wins, so one world can show a sunny sky in the main view and a studio in the view of an inventory. Copies of an environment share one state, so a change through one copy reaches every world and camera that holds it.

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
world:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, 0.7)})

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
| `gradient` | Three colors that blend by the height of each direction, the `zenithColor` overhead, the `horizonColor` at the horizon and the `groundColor` below it, which the table `gradient` holds. The background shows the disks of the sun and the moon of the world in front of it. |
| `atmosphere` | The sky of a planet with air, which the sun and the moon of the world light, from a blue noon through a red sunset to a night with stars. The [next section](#the-sky-of-an-atmosphere) explains it. |
| `shader` | The light that a shader of the app gives each direction, such as a painted sky or an aurora. A [section of its own](#the-sky-of-a-shader) explains it. |
| `studio` | A soft gray dome with a large softbox above and in front, a strip light on each side and a dim fill behind, so a product shows broad, clean highlights from every side. |
| `debug` | One color for each face of the cube, so a reflection shows which way each direction of the sky points. |

The `intensity` scales the light of every sky, in the units that the exposure of a view takes, which are nits under a [physical camera](cameras.md#physical-cameras). The `rotation` is a quaternion of length one that turns the whole sky, so the sun of a panorama moves without editing the image and a sky can tilt as well as turn around the up axis. The views turn the sky as they read it, and its ambient light and its reflections turn with it, so a sky that turns slowly over a day bakes nothing. A new `intensity` applies at once without [a bake](#how-the-renderer-bakes-an-environment), so an app fades any sky in every frame. Colors are sRGB, and the textures keep their own color space, linear for an image of high dynamic range and sRGB for a photo.

A panorama of high dynamic range, such as a photo of a sky in a Radiance `.hdr` file, keeps the true brightness of the sun and the clouds, so the sun casts a sharp highlight and the sky a soft fill. The asset `texture` loads it as linear half floats. The two edges of the image meet behind the middle without a seam.

The side of a face of the sky is the `resolution` of the environment, and a large panorama holds many texels for each of its pixels. The bake reads the mip level whose texels are as large as those pixels, so a small bright sun keeps its light at any resolution. The filter `linear` keeps the mip levels, and a texture made with `mipmaps = false` loses the light of the texels between the pixels of the sky.

```lua
local assets = require('haylen.assets')
local lighting3d = require('haylen.lighting3d')

local harbor = assets.texture('skies/harbor.hdr', {filter = 'linear'})
world.environment = lighting3d.newEnvironment({sky = 'panorama', texture = harbor})
```

A `gradient` is the cheapest sky for a game with flat colors, and its three colors can change with the level:

```lua
world.environment = lighting3d.newEnvironment({
    sky = 'gradient',
    gradient = {zenithColor = '#2B4C7E', horizonColor = '#F2B279', groundColor = '#3B3A36'},
})
```

A `faces` sky takes a list of six square images of one size, such as those that a tool of skies saved:

```lua
local faces = {}
for index, side in ipairs({'right', 'left', 'top', 'bottom', 'back', 'front'}) do
    faces[index] = assets.texture('skies/bay-' .. side .. '.png', {filter = 'linear'})
end
world.environment = lighting3d.newEnvironment({sky = 'faces', faces = faces})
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

## The sky of an atmosphere

The sky `atmosphere` works out the sky from the air of a planet and the sun over it. The air scatters blue light the most, so the sky is blue at noon. A low sun shines through much more air, which takes the blue away, so the sun turns red, the horizon glows and the zenith stays blue. After sunset the sky darkens through the twilight into the night. An app sets none of these colors: it turns the light of its sun, and the sky follows.

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
local sun = world:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, 0.7), castsShadows = true})
local camera = graphics3d.newCamera({clear = 'environment', position = m.vec3(0, 2, 6)})

-- Turning the light moves the sun through its sky, down to the horizon and under it.
local height = math.rad(4)
sun.direction = m.vec3(0, -math.sin(height), math.cos(height))
```

### The sun and the moon

The sky has no sun of its own. The directional lights of the world are its sun and its moon, so the shadows, the highlights and the sky always agree. The `skyBody` of a [light](lighting.md#the-lights-of-a-world) says what it is in the sky:

| Sky body | What the light is in the sky |
| --- | --- |
| `auto` | The sun, when no light names itself the sun and no other light of `auto` is brighter. The default. |
| `sun` | The sun. |
| `moon` | The moon. |
| `none` | Nothing. The light shines on the surfaces alone, as a fill light does. |

The choice reads the light that the app set and never the light that the air dimmed, so a sun that sets stays the sun. Among lights of the same strength, the one whose handle took the earlier place in the world wins, and it keeps that place when other lights leave. Two lights that both name themselves the sun, or the moon, follow the same rule: the brighter one shows. A moon that is the only light of its world shows as a sun, since `auto` cannot know, so give it `skyBody = 'moon'`. A world without a directional light has a dark sky, as a planet without a star has.

The `sourceAngle` of the light is the size of its disk, 0.0093 radians for the sun and the moon of the Earth. A light with a `sourceAngle` of 0 draws no disk and still lights the sky. The disk shows in the background alone. The bake of the ambient light and of the reflections, the faces of [reflection probes](reflection-probes.md) and the skies that a world captures leave it out, because the surfaces already take that light from the light itself, and the highlight of a smooth surface shows it.

A `gradient` sky shows the disks of the sun and the moon too, with a soft glow around each, over colors that stay as they are.

### The phases of the moon

The sun lights the moon of an atmosphere, as it lights the real one. A moon across the sky from the sun is full. A moon at a right angle to the sun shows half of its disk, and one close to the sun shows a thin crescent. The crescent always points toward the sun, also while the sun is under the horizon.

The `intensity` of the light is the light of the full moon, and the phase leaves a share of it for the surfaces and for the sky: about 38 percent for a half moon and almost nothing for a crescent. A world without a sun keeps a full moon. A game whose night needs the same light on every day turns the phases off with `moonPhases`:

```lua
world.environment = lighting3d.newEnvironment({sky = 'atmosphere', atmosphere = {moonPhases = false}})
```

### The stars

The sky of an atmosphere shows about nine thousand stars at night, as many as a person sees from a dark place. A few are bright and most are faint, and each has a tint from warm to blue. They come out as the sun sinks from 4 to 12 degrees under the horizon, and a world without a sun shows them all. The air dims and reddens a star near the horizon as it does the sun, and the moon hides the stars behind it.

The `starIntensity` of the environment is the light of the brightest stars, in the units of the sky and with its `intensity` on top. Its default of 1 shows them near white at an exposure of 1, and 0 leaves the stars out. The stars show in a sharp background alone. A `blur` of the background leaves them out, and they give the surfaces no light, so a night without a moon needs a light of its own, such as an `ambient` color.

The `rotation` of the environment and the rotation of its node turn the stars, and nothing else of this sky, so a night whose stars wheel around a pole turns a quaternion and bakes nothing. The [time of day](#the-time-of-day) gives that rotation for an hour and a place. [Temporal antialiasing](rendering.md#antialiasing) and motion blur take the turn of the stars as the motion of the whole sky, by day too, so an app that spins the stars fast under a bright sky blurs the glow of the air a little.

### The time of day

A `TimeOfDay3D` is a moment of a day at a place of a planet like the Earth. It tells where the sun, the moon and the stars stand. All three follow the one turn of the planet, so the stars wheel around a pole as high as the `latitude`, and the moon moves with them. The `moonAge` puts the moon against the sun, so its phase follows by itself.

The component `timeOfDay3d` applies such a moment to a world of [nodes](nodes.md). It turns the lights that the app made and named with `skyBody`, `'sun'` and `'moon'`, wherever they are in the tree. It also turns its own node with the stars, so put it on the node of the `environment3d`:

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
tree:add({name = 'Sun'}):addComponent('light3d', {skyBody = 'sun', intensity = 3, castsShadows = true})
tree:add({name = 'Moon'}):addComponent('light3d', {skyBody = 'moon', intensity = 0.2, color = '#b8c8ff', castsShadows = true})

local sky = tree:add({name = 'Sky'})
graphics3d.setEnvironment(sky:addComponent('environment3d'), lighting3d.newEnvironment({sky = 'atmosphere'}))
self.clock = sky:addComponent('timeOfDay3d', {hour = 8, day = 172, latitude = math.rad(40), dayLength = 600})
```

The `dayLength` is how many seconds a whole day lasts, ten minutes here. The default of 0 stands still, and the app sets the `hour` itself or lets a tween move it. A day that passes midnight goes on in the next one, with the `day` and the `moonAge` moved on. Every property can change at any time, and `self.clock:get('hour')` reads the hour of the game.

| Property | What it means |
| --- | --- |
| `hour` | The hour by the sun, which stands highest at 12. The hour 30 is six in the morning of the next day. |
| `day` | The day of the year, 1 for the first of January. The sun stands high in June in the north and in December in the south. |
| `latitude` | The place between the poles in radians, from `-math.pi / 2` in the south to `math.pi / 2` in the north. |
| `north` | The turn of the north in radians. The north is negative z and the east is positive x at 0, and it turns toward positive x. |
| `moonAge` | The days since the new moon, as the day starts. The moon is full after about 15 days and new again after 29.5. |

The sun stands where a real one does within two degrees. Two things are simpler than on the Earth. Every season is as long as the others, and a new moon always passes beside the sun, so no moon hides it by accident. An app that wants an eclipse turns its lights itself.

The component makes no light and changes only directions. How bright the sun and the moon arrive is the work of the [air](#how-the-air-dims-the-lights), so a world with another sky than an atmosphere, or with `dimsLights` off, keeps the light of a sun under the horizon until the app dims it.

A game with a clock of its own, or a world without nodes, uses the moment alone. It is a plain value that reads no clock:

```lua
local time = lighting3d.timeOfDay({hour = game.hour, day = game.day, latitude = math.rad(-23)})
sun.direction = time.sunDirection
moon.direction = time.moonDirection
world.environment.rotation = time.starRotation
```

### How the air dims the lights

The `intensity` of the sun is its light above the air. The air takes a part of it on the way down, more of the blue than of the red, so the surfaces of the world turn warm and dim as the sun sinks. The renderer works that out for each view at the height of the eye of its camera, once for the whole view and not for each surface. A camera in a plane at 10 kilometers therefore sees its wing in the white light up there, and it sees the ground far below in that same light. A camera on the ground sees the ground in the redder light down there.

A sun under the horizon of the camera gives no light and draws no shadow map. The properties of the light keep what the app wrote: `sun.intensity` never changes by itself. Two views of one world at different heights share the shadow maps. A camera with an environment of its own takes the air of that environment.

The moon lights the surfaces only once the sun is gone. Its light starts as the last edge of the sun sinks and is whole once the sun stands four degrees under the horizon, and at dawn it goes the same way back. A real moon gives so little light that nobody sees it by day. The shadow cascades go to the brightest directional light that casts shadows, so they follow the sun by day and the moon by night. They change from one to the other in the moment in which neither gives any light, so no shadow jumps and no light shines through a wall without its shadow. The disk of the moon shows in the sky by day all the same.

Turn `dimsLights` off to keep the light of the sun as the app set it, such as in a game that paints its own sunset light:

```lua
world.environment = lighting3d.newEnvironment({sky = 'atmosphere', atmosphere = {dimsLights = false}})
```

### The air over far surfaces

Painters know that far mountains look pale and blue. The air in front of them scatters the light of the sun toward the eye and takes a part of the light of the mountain. The renderer lays the same air over every surface that takes the [fog](fog.md) of its view, so a far hill fades into the sky behind it without a fog of its own. At noon in the default air, a dark hill 10 kilometers away already shines with a clear part of the light of the horizon, and at a few hundred meters the air is hard to see. A higher `hazeDensity` brings that closer.

The air of the sky is already in the sky, so the background takes none. A fog lies in front of the air, and a surface whose material has `fog = false` takes neither. Turn `aerialPerspective` off for a world whose far surfaces must stay clear, such as a map seen from far above:

```lua
world.environment = lighting3d.newEnvironment({sky = 'atmosphere', atmosphere = {aerialPerspective = false}})
```

The fragment stage works it out with one formula for each pixel, without an image, so it runs on every device. The formula has two limits:

- It takes the ground as flat and the light of the sun as the same along the whole ray. That holds for an eye near the ground. From a plane at 10 kilometers the far ground shows the light of the air up there, so its colors differ from those of the sky at the horizon.
- The light that the air scatters more than once comes from the ambient light of the environment. An `ambient` of `color` or `hemisphere` therefore tints the air with the color that the app chose. The `ambientIntensity` is a choice for the surfaces and changes nothing in the air.

### The air

The table `atmosphere` describes the air. Its defaults are clear air on the Earth, and most scenes change only the three amounts and the sea level:

| Key | What it does |
| --- | --- |
| `airDensity` | The amount of the gas of the air. More gives a paler sky and a redder sunset. |
| `hazeDensity` | The amount of dust and drops low in the air. More gives a white horizon and a wide glow around the sun. |
| `ozoneDensity` | The amount of ozone high in the air, which keeps the zenith blue at dusk. Its layer stands at 25 kilometers on every planet, so air that ends below it has none. |
| `groundColor` | The color of the ground of the planet, which shows under the horizon and brightens the air from below. |
| `seaLevel` | The height of the sea in the world, in meters. The eye sees the sky from its height above it. |
| `dimsLights` | Whether the air dims the sun and the moon for the surfaces. |
| `moonPhases` | Whether the moon shows its [phase](#the-phases-of-the-moon) and gives the light of it. |
| `aerialPerspective` | Whether the air lies over the surfaces far from the eye. |

The other keys describe another planet: how much light a meter of the air scatters and takes, how fast the air thins out, the `planetRadius` and the `thickness` of the air. The [reference](../lua-api/lighting3d.md#environment3d-properties) lists each one with its default.

```lua
-- A dusty planet: the air scatters red light the most, and much of it is dust.
world.environment = lighting3d.newEnvironment({
    sky = 'atmosphere',
    atmosphere = {
        airScattering = m.vec3(19.9e-6, 13.6e-6, 5.8e-6),
        hazeDensity = 6,
        ozoneDensity = 0,
        groundColor = '#8C5A3C',
        planetRadius = 3390000,
    },
})
```

The up axis of the world points away from the middle of the planet, and the horizon sinks as the camera climbs. The sea level lies in the world as it was before its [origin moved](world-cells.md#worlds-of-many-kilometers), so a world that moves its origin keeps its sky. A camera under the sea level sees the sky of the sea level. The light of the sky belongs to the sun, so the `rotation` of the environment and of its node turn the [stars](#the-stars) alone, and that of its background turns nothing: turn the light of the sun instead.

### Clouds

The `clouds` of an environment are one or two layers of clouds in the sky of an atmosphere. Nobody paints them: the sun and the moon light them through the air, so they are white at noon with darker undersides, warm at dusk, and bright at their thin edges toward the sun. The stars, the sun and the moon pass behind them.

```lua
world.environment = lighting3d.newEnvironment({
    sky = 'atmosphere',
    clouds = {
        {coverage = 0.45, height = 1500, size = 1800, wind = m.vec2(8, 3)},
        {coverage = 0.3, density = 1.5, height = 7000, size = 6000, wind = m.vec2(25, 0)},
    },
})
```

| Key | What it does |
| --- | --- |
| `coverage` | The share of the sky that the clouds cover, from 0 for none to 1 for a closed sky. |
| `density` | How thick the clouds are. A veil of thin clouds has about 1, and dark rain clouds have 20 or more. |
| `height` | How high the layer lies over the sea level, in meters. |
| `size` | How wide one cloud is, in meters. |
| `wind` | How fast the clouds drift along the x and the z axis of the world, in meters per second. |
| `color` | A color that the light of the clouds takes on, such as a grey for smoke. |
| `shadow` | How much of the shadow of the clouds falls on the world, from 0 for none to 1. |

A layer is a thin shell around the planet, so its clouds come closer together toward the horizon and melt into the air there. A camera can fly through a layer and see it from above. A layer without a `thickness` is flat, so it fades within 50 meters of the camera as the camera passes through it.

Flat clouds are a part of the sky, and the sky lies behind everything. So the meshes of the world always show in front of the clouds: a mountain higher than the layer never sinks into it, and from a plane over the clouds the ground that is a mesh stays in sight. Leave the ground out, or end it with the `farPlane` of the camera, where a camera flies over the clouds.

The clouds drift with the time of the world. A world whose `timeScale` is 0 stands still, and so do its clouds. Every device shows the same clouds at the same time. A `wind` that changes moves them on from where they are, so nothing jumps, and every option can change in each frame, such as the `coverage` of a storm that comes in over ten seconds:

```lua
local function setStorm(share)
    world.environment.clouds = {{coverage = 0.3 + 0.7 * share, density = 6 + 20 * share, wind = m.vec2(8 + 12 * share, 3)}}
end
```

The other skies hold a picture or colors of their own and take no clouds, so `clouds` over them raises an error. To change such an environment to another sky, set its `clouds` to `nil` first.

### Clouds with a body

A `thickness` gives the clouds of one layer a body, which rises from the `height` of the layer by that many meters. The clouds then stand in the world: a mountain sinks into them, a plane flies through them, and their sides show from beside and from above. The other layer stays flat, such as a thin veil high over them.

```lua
environment.clouds = {
    {coverage = 0.5, density = 24, height = 1500, thickness = 2000, size = 3000, wind = m.vec2(10, 3)},
    {coverage = 0.4, density = 1, height = 8000, size = 6000},
}
```

The clouds stand in the same places as the flat clouds of the same layer, with the same `density` from the bottom to the top, so an app turns the `thickness` on without painting its sky again. A thick cloud fills its layer, and a thin one stays low. The option `erosion` tells how much the edges fray: 0 leaves them round and soft, and 1 tears them into wisps. A `density` of 20 or more suits clouds with a body, since the sun has a long way through them.

The camera marches through the layer: it takes up to 64 steps along the ray of each pixel of an image of half the size of the view, up to the surface that the pixel shows, and 6 steps from each of them toward the sun and the moon. The `clouds` of the [quality](rendering.md#quality) set these numbers. The preset `medium`, which phones start with, takes an image of a quarter of the size, 32 steps and 3 steps, and the preset `low` shows the flat form. In each frame one pixel in every square of four marches, and the others keep what they showed in the frame before, moved with the camera and the wind. A cut of the camera, clouds that change at once or a sun that jumps march through all of them in that frame. From 20 to 30 kilometers away the clouds give way to the flat form of their layer, which looks the same there. The flat form also shows in the ambient light and the reflections, in a view that traces paths, in a camera without a perspective, in impostors, in the cells of a model atlas and on the [portable tier](post-processing.md). The kind `volumetricClouds` of [`graphics3d.capabilities()`](../lua-api/graphics3d.md#graphics3dcapabilities) tells whether a device marches.

The clouds read the depth of the surfaces, so an app that lists `graphics3d.features` keeps the feature `screenEffects` for them, as the [rendering guide](rendering.md#features-of-3d) explains. Their shape comes from two volumes of noise of 2.5 MB together, which draw once and leave when no view shows such clouds. The images of a view of 1920 by 1080 pixels take 14 MB at half the size and 4 MB at a quarter.

A view that holds still under clouds that do not drift gathers them for 32 frames, which takes the last of the noise out, and then marches no more. An app whose `window.redraw` is `onChange` draws those frames by itself and then rests. A capture waits for them too.

A mirror and water that reflects the world draw a view of their own, which marches through the clouds once more. A view with `feedsWorld`, as water draws, takes half of the steps. A mirror costs as much as its image has pixels, so a smaller render target is the best way to make it cheap:

```lua
local reflection = graphics.newRenderTarget(480, 270, {filter = 'linear', depthFormat = 'depth32Float'})
graphics.beginCapture(reflection)
graphics3d.render(world, mirrored, {feedsWorld = true})
graphics.endCapture()
```

A flat layer between the camera and the clouds with a body draws over them, such as a low haze seen from the ground. Blended surfaces, such as glass, smoke and particles, write no depth, so each instance draws whole, before the clouds or behind them. An instance goes behind them once enough cloud lies between it and the camera to hide most of it, measured to the center of its bounds or to its `sortPoint`. Split a trail of smoke that enters a cloud into several instances, so each one hides in its turn. With [weighted transparency](materials.md#weighted-transparency) every weighted surface draws before the clouds.

### The light and the motion of clouds

**The shadow.** The first layer that shows, with a `coverage` and a `density` above 0, throws the shapes of its clouds on the world, along the light of the sun and of the moon. A second layer dims that light evenly, by as much as its clouds take on average. The shadow needs no shadow map, so it reaches as far as the camera sees. Three cases take the even light for that layer too:

- A sun lower than about 17 degrees fades the shapes into their mean, because they would stretch without end, and under 6 degrees only the mean is left.
- A light with a `cookie` of its own keeps the cookie, since a light throws one picture.
- A light that shines through the [caustics](surfaces.md#caustics) of a water keeps the caustics.

The [fog](fog.md) of the world takes the shadow too. A [`volumetric`](fog.md#shafts-shadows-and-lamps-in-the-fog) fog shows the gaps between the clouds as shafts of light, while the glow of the sun in any other fog takes only the even light.

What stands higher than the layer, such as a mountain or a plane, takes no shadow from its shapes. In clouds with a body the shadow grows from their top, where nothing falls on a surface, to their base, where all of it does, so a mountain that rises through them darkens little by little toward its foot. The even light goes by the height of the camera and not of the surface, so a camera that climbs through a layer that dims evenly sees the ground without that dimming.

**The ambient light and the reflections.** The clouds are part of the sky that the environment bakes, as the first camera of a frame sees them. A drifting cloud changes that light slowly, so the renderer bakes again only after the clouds moved by one degree in the sky, and at most once in each second. On the [portable tier](post-processing.md) it waits for four degrees and four seconds. The new reflections blend in over a few frames, so a sharp reflection never jumps. Clouds that stand still bake nothing.

**Motion.** Temporal antialiasing and motion blur follow the clouds. A pixel holds one motion, so where two layers show, it is that of the layer closest to the camera. Clouds with a body give their own motion, at their own distance, to each pixel that they hide by half or more. A `blur` of the background shows the clouds of the bake, and dims the sun and the moon by the mean of the clouds.

The first clouds make a tile of noise of 1024 by 1024 pixels, about 5 MB with its mip levels, and a picture of the shadow of up to 512 by 512 pixels, 1 MB. The tile draws once, and the shadow only when the `coverage`, the `density` or the `shadow` of the first layer changes. An app without clouds makes neither.

### The brightness of the sky

The sky is in the units of the lights, so `intensity = 1` gives the sky that belongs to the sun. The real sky is much darker than the ground that the sun lights: at noon it gives the ground less than a tenth of the light of the sun. A game that wants a brighter sky raises the `intensity` of the environment, and one with real units gives the sun 120000 lux under a [physical camera](cameras.md#physical-cameras).

The values between a midday sun and a night lit by the moon span more than a half float holds, so the renderer keeps the sky as shares of the light of its brighter body, and the light, the `intensity` and the exposure of the view join them in full floats inside the shaders. So neither a sun of 120000 lux nor a moon of a quarter of a lux loses anything in the bake. The disk of the sun is the one part that can pass the brightest light of the image of a view, 65504 after the exposure. There it stays at that brightest light, as the sensor of a camera saturates, while bloom and glare still see a very bright disk.

### What it costs

The renderer draws the sky into small tables of half floats, the same on every device:

| Table | Size | Memory | Drawn again |
| --- | --- | --- | --- |
| The light that the air lets through | 256 by 64 | 128 KB | When the air changes. |
| The light that the air scatters more than once | 32 by 32 | 8 KB | When the air changes. |
| The sky as an eye sees it | 256 by 128 | 256 KB | When the sun or the moon moves by about a hundredth of a degree, its light changes, or the eye climbs or sinks by more than a meter and a thousandth of its height. |

Environments with the same air share the first two tables, and the views of one world at about the same height share the third. The background reads the third table. The ambient light and the reflections bake from it into the cubes that every [environment bakes](#how-the-renderer-bakes-an-environment), once for the views of a world within about 50 meters or a twentieth of their height, so a camera that climbs a stair bakes nothing.

A sun, a moon or an air that moves on never bakes the cubes in one frame, and neither does a sky `gradient` whose colors move on through a day, in every frame or in steps such as one for each hour. The background, the light of the sun and the brightness of the sky follow in the same frame, while the colors of the ambient light and the reflections follow through a bake that takes 7 frames: one for the sky, and one for each face of the reflection. The reflections change once the whole bake is ready, and the ambient light moves to its new colors over 8 frames, so nothing flickers. A sun that moves in every frame starts the next bake as soon as the one before ends, so the light trails it by a fraction of a second. A sky that jumps bakes whole in one frame instead, as the first one does, so a cut from noon to dusk shows no wrong color: a sun or a moon that moves by more than 3 degrees in a frame, comes, leaves or changes its hue, an air that changes by more than a tenth, a gradient of which the light of a color changes by more than half of the brightest one, or an eye that rises or sinks by more than 500 meters and a tenth of its height. [`graphics3d.settling()`](../lua-api/graphics3d.md#graphics3dsettling) stays `true` until the light has arrived, an app that redraws on change keeps drawing until then, and a [capture](../lua-api/graphics3d.md#graphics3dcaptureasyncworld-camera-options) waits for it.

Such a bake filters into a second reflection cube, which the environment makes the first time its sun or its colors move. At the default `resolution` of 256 it takes 4 MB, and at 64 a quarter of a megabyte. A sun that stands still bakes nothing and needs no second cube. On a modest phone, give an environment whose sun moves a `resolution` of 64, which bakes a sixteenth of the pixels.

## The sky of a shader

An app draws a sky of its own with a shader: the painted sky of a cartoon, an alien sky with two rings, bands of an aurora or a dome of drifting clouds. The sky `shader` takes it in the option `shader`, and it is a sky like every other. It shows behind the surfaces, its ambient light and its reflections light them, probes and captures see it, and the `intensity`, the `rotation` and the `background` of the environment work on it.

The source of a sky shader includes `haylen/3d/sky3d.glsl` and defines one function, `haylen_sky`, which answers with the linear light that comes from a direction. The library declares the program with all its variants, so the source holds nothing else. Its own uniform blocks start at binding 2, and its own textures at binding 0.

```glsl
@include haylen/3d/sky3d.glsl

@block sky_fragment
layout(binding=2) uniform dusk {
    vec4 zenith_color;
    vec4 horizon_color;
    float band_speed;
};

vec3 haylen_sky(HaylenSky s) {
    float height = max(s.direction.y, 0.0);
    vec3 light = mix(horizon_color.rgb, zenith_color.rgb, sqrt(height));
    light += 0.05 * sin(s.direction.y * 40.0 + s.time * band_speed);

    if (!s.lights && dot(s.direction, s.sun_direction) > cos(s.sun_radius)) {
        light += s.sun_light;
    }
    return max(light, vec3(0.0));
}
@end
```

The structure `HaylenSky` tells the function what it draws:

| Field | Type | What it holds |
| --- | --- | --- |
| `direction` | `vec3` | The direction of the pixel, of length 1, in the space of the sky with `y` up, before the `rotation` of the environment turns it. |
| `time` | `float` | The time of the world in seconds. |
| `lights` | `bool` | Whether the picture lights surfaces instead of standing behind them, as in the bake of the environment. A sky leaves the disks of its sun and its moon out there, since the lights of the world already give that light. |
| `sun_direction`, `moon_direction` | `vec3` | The direction toward the sun and the moon of the world, in the space of the sky. |
| `sun_radius`, `moon_radius` | `float` | The angle from the middle of the disk to its edge in radians. |
| `sun_light`, `moon_light` | `vec3` | The light that the sun and the moon give a surface that faces them, as the app set it, 0 in a world without them. The light of the moon is that of a full moon, since only an atmosphere works out its phase. |

The engine draws no sun, moon or stars of its own over a sky shader, so the shader decides how they look, or whether they show at all.

The option `values` sets the uniforms and the textures of the shader by name, and the method `set` changes one later. A color reaches the shader with its numbers as they are, so write the light itself. Every uniform is a field of the environment too, so a [tween](../lua-api/tween.md) moves it.

```lua
local assets = require('haylen.assets')
local lighting3d = require('haylen.lighting3d')

local sky = lighting3d.newEnvironment({
    sky = 'shader',
    shader = assets.shader('shaders/dusk.shader'),
    values = {zenith_color = {r = 0.01, g = 0.02, b = 0.1, a = 1}, horizon_color = {r = 0.9, g = 0.37, b = 0.15, a = 1}, band_speed = 0.2},
})
world.environment = sky

sky:set('horizon_color', {r = 0.54, g = 0.09, b = 0.15, a = 1})
```

### The time of a sky shader

A sky shader that reads `time` moves in the background of every frame, and the light that it gives the surfaces follows, so a mirror shows the aurora that stands over it now. The option `lightInterval` names the seconds of the time of the world between two bakes of that light, half a second by default. A sky that changes little, such as one whose stars turn slowly over a field without a mirror, takes a longer interval and saves the bakes that nobody sees. An interval of 0 bakes nothing for the time alone, so the light stands still until a value changes:

```lua
aurora.lightInterval = 0
```

The time stops while the world is paused, and so does the light. It is a number of 32 bits, the same that a [surface shader](surfaces.md) reads, so its steps grow with it: about a millisecond after three hours and 8 milliseconds after a day. A sky that moves fast in an app that runs for days, such as a sign in a shop, takes its phase from a uniform that the app sets and starts over.

An app whose `window.redraw` is `onChange` draws a frame at every refresh while it shows a sky that reads `time`, and rests again with any other sky shader.

### When the light of a sky shader follows

The first sky of a view bakes whole before the view shows, so no frame shows surfaces without their light. After that, the background shows a new value in the same frame, and the light follows [through a bake of 7 frames](#what-it-costs) and moves to its new colors, and the reflections to their new picture, over 8 more. These changes start such a bake: a value or a texture that `set` changed, the sun and the moon of the world where the shader reads them, and the time that `lightInterval` names. A change while a bake runs waits for its end, and the next bake takes the newest values, so a value that a tween moves in every frame costs one bake after another and never two at once. A `set` with the value that the uniform already holds bakes nothing. A sun or a moon that jumps, as at a cut, bakes the light whole in one frame, as in an atmosphere.

Another shader, or a shader that hot reload compiled again, compiles in the background while the view keeps the sky and the light that it had, those of another environment too. A shader that does not compile leaves the sky as it is, and the log names the mistake.

A bake draws the function for every pixel of the six faces of the cube in the first of its frames: about 393,000 pixels at the default `resolution` of 256, close to half of a screen of 1280 by 720, and 25,000 at 64. WebGL2 runs every sky shader with the same steps, and no step is smaller there, so this frame costs a phone in a browser the most. Give a costly sky that changes while the app runs a `resolution` of 64, whose light looks the same on every surface but a mirror.

A [mirror](cameras.md#mirrors-refractors-and-portals) runs the function again for the pixels that it shows. A `blur` of the background and a `ground` read the baked sky instead, so they move only when the light does.

### Skies that move and stay sharp

Temporal antialiasing and motion blur follow each point of the image from one frame to the next. They know how the camera and the `rotation` of the environment turn the sky, but not what a shader does inside its function, so the detail of a sky that moves by itself softens a little. A second function tells them. It takes the pixel and another time, and it answers with the direction that showed at that time what the pixel shows now. The line below the block compiles it:

```glsl
@include haylen/3d/sky3d.glsl
@include haylen/noise.glsl

@block sky_fragment
layout(binding=2) uniform star_field {
    float star_speed;
};

@include_block haylen_noise

vec3 turned(vec3 direction, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return vec3(c * direction.x + s * direction.z, direction.y, c * direction.z - s * direction.x);
}

vec3 haylen_sky(HaylenSky s) {
    vec3 seen = turned(s.direction, -star_speed * s.time);
    return vec3(step(0.997, haylen_noise_unit(haylen_hash_cell3d(ivec3(floor(seen * 200.0))))));
}

vec3 haylen_sky_before(HaylenSky s, float time) {
    return turned(s.direction, star_speed * (time - s.time));
}
@end

@variants sky3d (motion) [stereo]
```

A pixel has one motion. A sky of several layers that drift apart answers for the one with the sharpest detail, and a sky without sharp detail needs no such function.

### Sky shaders in a path traced view

A [path traced view](path-tracing.md) shows the shader itself behind the surfaces, and its paths take their light from the baked cube. It holds the time of the first path, so a sky that moves stays sharp while the paths gather, and a `lightInterval` that passes keeps them. A value, a texture, a sun or a moon that changes starts the paths over.

## Ambient light

The option `ambient` picks where the soft light from every side comes from:

| Ambient | Light |
| --- | --- |
| `sky` | The sky itself, so a blue sky tints the shadows blue and a sunset warms them. The default. |
| `color` | The `ambientColor` from every side. |
| `hemisphere` | A gradient from the `ambientColor` above to the `groundColor` below, as the open sky over a field. |
| `harmonics` | The nine spherical harmonics of the `ambientHarmonics`, such as the light of a room that a runtime of augmented reality estimates, which the views of its session take by themselves, as the [guide of augmented reality](../xr/augmented-reality.md#the-light-around-the-person) explains. |

The `ambientIntensity` scales the ambient light and the `reflectionIntensity` scales the reflection, apart from each other and from the background, so an artist can dim the reflections of a scene without darkening it. The ambient light of a `color`, `hemisphere` or `harmonics` environment does not take the `intensity` of the sky, so the sky and the fill light of a scene are set apart. The occlusion texture of a material and the ambient occlusion of the screen darken this light in creases, as they darken the light of ambient and hemisphere lights. Inside a room, [light probes](light-probes.md) take its place with the light that the walls throw back.

```lua
-- A sunset shows in the paint of a car, while an even fill light keeps its dark side readable.
world.environment = lighting3d.newEnvironment({
    sky = 'atmosphere',
    ambient = 'hemisphere',
    ambientColor = '#9DB8D9',
    groundColor = '#4A4036',
    ambientIntensity = 0.6,
})
```

The harmonics come from any light that the app adds up in a [`LightHarmonics3D`](../lua-api/lighting3d.md#lightharmonics3d):

```lua
local room = lighting3d.newLightHarmonics()
room:addLight(m.vec3(0, 1, 0), m.vec3(1, 0.9, 0.8), 1.5)
room:addLight(m.vec3(1, 0, 0), m.vec3(0.2, 0.3, 0.6), 0.8)
world.environment = lighting3d.newEnvironment({sky = 'studio', ambient = 'harmonics', ambientHarmonics = room.colors})
```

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

An [orthographic](cameras.md) view looks in one direction at every pixel, so its background would be one flat color. It shows the sky as a picture spread over the view instead, while the light, the reflections and the fog of the view follow its parallel rays.

### A panorama on the ground

A sky is far away on every side, so a car in front of a panorama of a square seems to float: the pavement of the picture turns with the camera and never passes under it. The `ground` of the background lays the lower half of the picture on a flat disc of the world, and the rest of it on a dome over that disc. The car then stands on the pavement, which passes under a camera that drives around it.

```lua
world.environment = lighting3d.newEnvironment({
    sky = 'panorama',
    texture = panorama,
    background = {ground = {center = m.vec3(0, 0, 0), radius = 40, height = 1.6}},
})
```

- The `center` is the middle of the ground in the world, and its `y` is the height of the floor that the objects stand on. It stays in its place when the world moves its [origin](world-cells.md#worlds-of-many-kilometers).
- The `height` is how high over the ground the camera that took the panorama stood, 1.6 meters by default. A wrong height makes everything on the ground look too large or too small.
- The `radius` is how far the ground reaches before the dome begins, 50 meters by default. Choose it near the distance of the walls, trees or houses of the picture, which stand on the dome.

The picture is right from the place it was taken at, `height` meters over the center, and it stretches as the camera moves away from there, most of all what stands up from the ground near the center, such as a lamp post of the picture. So keep the camera within a small part of the radius. A camera that leaves the dome sees the picture from its edge.

The ground is a part of the background alone. The ambient light and the reflections of the surfaces keep the sky that is far away on every side, while [reflection probes](reflection-probes.md) and mirrors, which look at the background, see the ground. It takes no light and no shadow, so lay a plane of the material model [`'shadowOnly'`](materials.md#models-of-a-material) at the height of the center to catch the shadows of the objects. The skies `'gradient'` and `'atmosphere'` refuse a ground, because their own ground is far away: give their worlds a mesh to stand on.

## Environments on nodes

A scene built of [nodes](nodes.md) gives its world an environment through the `environment3d` component, so the sky lives in the scene with everything else. The node that holds the component turns the sky: the whole rotation of the node turns the sky after the `rotation` of the environment, and the views turn the sky as they read it, so turning the node never bakes. The first component of a tree whose node is on and that holds an environment wins, so a scene switches from day to night by turning one node off and another on. Once no component is on, the world has no environment again.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local day = tree:add({name = 'day', rotation = m.fromAxisAngle(m.up(), 1.2)})
local harbor = assets.texture('skies/harbor.hdr', {filter = 'linear'})
graphics3d.setEnvironment(day:addComponent('environment3d'), lighting3d.newEnvironment({sky = 'panorama', texture = harbor}))
```

The render world keeps that rotation in its `environmentRotation`, a quaternion, which an app also sets itself, so two worlds that share one environment show its sky turned apart. A camera with an environment of its own takes the `rotation` of that environment alone.

```lua
local studio = lighting3d.newEnvironment({sky = 'studio'})
stage.environment = studio
preview.environment = studio
preview.environmentRotation = m.fromAxisAngle(m.up(), math.pi / 2)
```

## Skies captured from the scene

A sky can come from the scene itself, so a shiny car in a garage reflects the walls, the lamps and the open door around it instead of a sky far away. The function [`graphics3d.captureSkyAsync`](../lua-api/graphics3d.md#graphics3dcaptureskyasyncworld-camera-environment-options) draws the world six times in one frame from the position of a camera, once along each axis of the world with a field of view of 90 degrees, into images of half floats, and the environment becomes a `faces` sky of those images with its other options as they were, besides its `clouds`, which leave it because the faces hold them already. The views of the capture keep the settings of the camera, such as its layers, its clear and its near and far planes, and leave out its turn, its exposure, its post chain with the tone mapping, its effects of the screen and its antialiasing, so the faces hold the light of the world as the views that read the environment take it. A world that is new needs some frames until its shaders compiled and the light of its sky and its probes arrived, so the capture draws the six views again in each frame until one shows everything, and the environment keeps its own sky until then. The same holds right after a change of the sky of that world: the capture waits for the new light, while the views of the app show the old one until it arrives. A sky that goes on changing, as under a sun that moves all day, holds a capture back for 60 frames at most. The promise answers with the environment once it holds the faces, and the next frame bakes them as it bakes every sky.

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

A sky holds one place for the whole world, while a [reflection probe](reflection-probes.md) gives its light to the surfaces of one room and captures by itself. A capture costs six views in each frame that it draws, so an app captures again only when the scene around the probe changes, such as when a door opens, or when the event [`graphicsRestored`](../lua-api/graphics.md#events) tells that the GPU lost the images. The C++ function is `Renderer3D::captureSky` of `haylen/3d/graphics/Renderer3D.hpp`, which takes the same world, camera, environment and options and calls its callback with an empty sentence once the environment holds the faces.

## How the renderer bakes an environment

The renderer turns each environment into three things the first time a view draws it and after each change of its sky:

- A cube of the sky in half floats, with faces of `resolution` pixels, 256 by default, a power of 2 from 16 to 2048.
- A cube of the reflection, whose mip levels hold the sky filtered by the reflection of GGX at a roughness that grows with each level, so a surface reads its reflection in one lookup.
- The ambient light as nine spherical harmonics, a few numbers that describe a blurred sky, which the surfaces read without a texture.

A bake draws a few dozen small passes in one frame. The sky of an atmosphere changes with the sun, the moon and the height of the eye, so its later bakes [spread over several frames](#what-it-costs) instead. The renderer keeps the bake of an environment for as long as a view draws it and lets it go 120 frames after the last view that drew it. A change of the rotation, of the `ambientIntensity`, of the `reflectionIntensity` or of the background applies at once without a bake, and so does the `intensity`, since the cubes hold every sky at an intensity of 1. A change of the ambient light of `color`, `hemisphere` or `harmonics` computes its harmonics on the CPU, and a change of the ambient light of the sky reads them back from the GPU a few frames later. While that read waits, the frame counts as incomplete, so the splash screen and a screen of the navigation wait for it.

A device that draws, filters or makes the mip levels of no images of half floats draws its views without their environments, and the log says so once.

## Environments from C++

The C++ type is `lighting3d::Environment3D` of `haylen/3d/lighting/Environment3D.hpp`. Its options are a plain struct, and `Environment3D::create` checks them with the sentences that the [reference](../lua-api/lighting3d.md#errors) lists.

<!-- example
void example(haylen::graphics3d::RenderWorld3D& world)
-->
```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"

using haylen::lighting3d::Environment3D;

Environment3D::Options options;
options.sky = Environment3D::Sky::Atmosphere;
options.atmosphere.hazeDensity = 2.0F;
options.ambient = Environment3D::Ambient::Hemisphere;
options.ambientColor = haylen::math::Color::fromHex(0xFF9DB8D9);
options.groundColor = haylen::math::Color::fromHex(0xFF4A4036);
world.setEnvironment(Environment3D::create(options));

const haylen::graphics3d::LightInstance3D sun = world.addLight({.intensity = 10.0F, .direction = {0.3F, -0.6F, 0.7F}, .skyBody = haylen::lighting3d::Light3D::SkyBody::Sun});
```

The layers of clouds are options too, and a `lighting3d::TimeOfDay3D` of `haylen/3d/lighting/TimeOfDay3D.hpp` tells where the sun, the moon and the stars stand. The function `RenderWorld3D::setLight` turns the light of the sun:

<!-- example
void example(haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::LightInstance3D sun, haylen::lighting3d::Environment3D::Options options)
-->
```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/TimeOfDay3D.hpp"

using haylen::lighting3d::Environment3D;

const haylen::lighting3d::TimeOfDay3D time({.hour = 18.0F, .latitude = 0.7F});
haylen::lighting3d::Light3D light = world.getLight(sun);
light.direction = time.getSunDirection();
world.setLight(sun, light);

options.clouds[0] = Environment3D::CloudLayer{.coverage = 0.4F, .wind = {12.0F, 3.0F}};
options.rotation = time.getStarRotation();
world.setEnvironment(Environment3D::create(options));
```

The sky of a shader takes the shader and its values in the same options, and `set` and `setTexture` change them later:

```cpp
Environment3D::Options dusk;
dusk.sky = Environment3D::Sky::Shader;
dusk.shader = shader;
dusk.lightInterval = 0.5F;

Environment3D sky = Environment3D::create(dusk);
sky.set("band_speed", std::array{0.2F});
world.setEnvironment(sky);
```

A camera takes an environment of its own in its field `environment`, and `Camera3D::Clear::Environment` shows its background.

The 3D graphics plugin holds the `environment3d` component type, which `Graphics3DPlugin::getEnvironmentType` returns, and `Graphics3DPlugin::setEnvironment` gives a component its environment. `RenderWorld3D::setEnvironmentRotation` turns the sky of one world.

<!-- example
void example(haylen::core::Engine& engine, haylen::nodes3d::Node3D node, const haylen::lighting3d::Environment3D::Options& options)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"

haylen::graphics3d::Graphics3DPlugin& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const haylen::nodes::Component component = node.addComponent(graphics.getEnvironmentType());
graphics.setEnvironment(component, haylen::lighting3d::Environment3D::create(options));
```
