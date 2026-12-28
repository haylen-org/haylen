# 📖 `haylen.lighting3d`

The module `haylen.lighting3d` makes the environments of 3D worlds and cameras: the sky around a scene, the ambient light and the reflections that it gives the surfaces, and the background that a view shows behind them. It also makes the fog that lies between the eye and the scene, holds the light of [light probes](../3d/light-probes.md) and reads the profiles of real lamps, which the [lights](graphics3d.md#lightinstance3d) of a world shine by. The [environment guide](../3d/environment.md) explains how an environment lights a scene and what a bake costs, and the [fog guide](../3d/fog.md) shows what a fog does.

```lua
local lighting3d = require('haylen.lighting3d')
```

## Functions

The module has these functions, which the sections of what they make describe.

| Function | Returns | Section |
| --- | --- | --- |
| [`lighting3d.newEnvironment(options)`](#lighting3dnewenvironmentoptions) | A new environment | [Environment3D](#environment3d) |
| [`lighting3d.newFog(options)`](#lighting3dnewfogoptions) | A new fog | [Fog3D](#fog3d) |
| [`lighting3d.newLightHarmonics(colors)`](#lighting3dnewlightharmonicscolors) | The light around a point | [LightHarmonics3D](#lightharmonics3d) |
| [`lighting3d.newLightProbes(options)`](#lighting3dnewlightprobesoptions) | The light of a grid of probes | [LightProbes3D](#lightprobes3d) |
| [`lighting3d.newLightProfile(text, name)`](#lighting3dnewlightprofiletext-name) | A new light profile | [LightProfile3D](#lightprofile3d) |
| [`lighting3d.newLightProfileFromSamples(options)`](#lighting3dnewlightprofilefromsamplesoptions) | A new light profile | [LightProfile3D](#lightprofile3d) |
| [`lighting3d.timeOfDay(options)`](#lighting3dtimeofdayoptions) | A moment of a day | [TimeOfDay3D](#timeofday3d) |

## Environment3D

An `Environment3D` is the sky of a scene with the light that it gives the surfaces. A render world takes one in its property [`environment`](graphics3d.md#renderworld3d), and a camera takes one of its own in its property [`environment`](graphics3d.md#camera3d), which wins over the environment of the world. Two values compare equal with `==` when they are the same environment, and a change through one value reaches every world and camera that holds it.

### lighting3d.newEnvironment(options)

Returns a new environment. The table `options` is optional and takes the keys of the properties, each with its default:

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world.environment = lighting3d.newEnvironment({
    sky = 'atmosphere',
    atmosphere = {hazeDensity = 2, seaLevel = -4},
    ambient = 'sky',
    background = {blur = 0.2},
})
world:addLight({type = 'directional', intensity = 10, direction = m.vec3(-0.4, -0.5, -0.77)})
```

### Environment3D properties

Every property reads and writes, and a write takes the checks of `lighting3d.newEnvironment`.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `sky` | string | `'color'` | `'color'`, `'panorama'`, `'cube'`, `'faces'`, `'gradient'`, `'atmosphere'`, `'shader'`, `'studio'` or `'debug'`, the source of the sky, as the [guide](../3d/environment.md#skies) explains. |
| `color` | `Color` | `'#8C9AA8'` | The sRGB color of a `'color'` sky. |
| `texture` | `Texture` or `nil` | `nil` | The flat panorama of a `'panorama'` sky, twice as wide as it is tall, or the cube of a `'cube'` sky. |
| `faces` | list of six `Texture` or `nil` | `nil` | The six square flat textures of one size of a `'faces'` sky, in the order +X, -X, +Y, -Y, +Z and -Z, each what a camera at the middle of the cube sees along the axis of its face with a field of view of 90 degrees, such as the faces that [`graphics3d.captureSkyAsync`](graphics3d.md#graphics3dcaptureskyasyncworld-camera-environment-options) draws. `nil` takes them away. |
| `gradient` | table | the defaults of its keys | The colors of a `'gradient'` sky, which read and write as one table: the sRGB colors `zenithColor`, `'#3A6FB4'` by default, `horizonColor`, `'#C9DCEB'`, and `groundColor`, `'#5A5148'`. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `atmosphere` | table | the defaults of its keys | The air of an `'atmosphere'` sky, which reads and writes as [one table](#the-table-of-an-atmosphere). A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `clouds` | list of tables or `nil` | `nil` | One or two layers of clouds of an `'atmosphere'` sky, each [a table](#the-table-of-a-layer-of-clouds) that takes the defaults for what it leaves out. The list reads as a copy, so write it back to change a layer. `nil` takes the clouds away. |
| `starIntensity` | number | `1` | The light of the brightest [stars](../3d/environment.md#the-stars) of the night of an `'atmosphere'` sky, in the units of the sky, 0 or more, and 0 for a sky without stars. |
| `shader` | `Shader` or `nil` | `nil` | The shader of a `'shader'` sky, whose source includes `haylen/3d/sky3d.glsl`, as the [guide](../3d/environment.md#the-sky-of-a-shader) explains. Another shader starts without values. |
| `lightInterval` | number | `0.5` | The seconds of the time of the world after which a `'shader'` sky that reads the time bakes its light and its reflections again, and 0 for a light that stands still until a value changes. |
| `intensity` | number | `1` | The factor of the light of the sky, 0 or more. A new value [bakes](../3d/environment.md#how-the-renderer-bakes-an-environment) every sky but an atmosphere again. |
| `rotation` | `Quat` | identity | The rotation of the whole sky, a quaternion of length one, which turns its ambient light and its reflections with it. The sky of an `'atmosphere'` follows the sun of the world, so the rotation turns its stars alone. |
| `ambient` | string | `'sky'` | `'sky'`, `'color'`, `'hemisphere'` or `'harmonics'`, where the ambient light comes from, as the [guide](../3d/environment.md#ambient-light) explains. |
| `ambientColor` | `Color` | white | The sRGB color of a `'color'` ambient light, and the color above of a `'hemisphere'` one. |
| `groundColor` | `Color` | black | The sRGB color below of a `'hemisphere'` ambient light. |
| `ambientHarmonics` | list of `Vec3` | nine zero vectors | The nine spherical harmonics of the radiance of a `'harmonics'` ambient light in linear light, in the order of their bands and in the units of the sky, such as the `colors` of a [`LightHarmonics3D`](#lightharmonics3d). |
| `ambientIntensity` | number | `1` | The factor of the ambient light, 0 or more. |
| `reflectionIntensity` | number | `1` | The factor of the reflection of the sky in the surfaces, 0 or more. |
| `background` | table | `blur` of `0`, `intensity` of `1`, `rotation` of the identity and no `ground` | The background, which reads and writes as one table: `blur`, from `0`, sharp, to `1`, as blurred as the roughest reflection, `intensity`, the factor of its light, `rotation`, a quaternion of length one that turns the background before the rotation of the sky turns it, and `ground`, a table that lays the lower half of the sky [on the ground](../3d/environment.md#a-panorama-on-the-ground) with its `center`, a point of the world of `(0, 0, 0)` by default, its `radius` of `50` meters and the `height` of `1.6` meters over it that the sky was seen from. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `resolution` | integer | `256` | The side in pixels of the faces of the cube that the sky bakes into, a power of 2 from 16 to 2048. |

The table of `lighting3d.newEnvironment` also takes `values`, a table with the uniforms and the textures of its `shader` by name. Every uniform and every texture of the shader is a property of the environment too, such as `sky.band_speed`, which a tween moves. A name that the environment has itself, such as `color`, stays the property of the table above, so only `set` and `get` reach a uniform of that name.

### environment:set(name, value)

Sets a uniform or a texture of the shader of the sky by its name in the source, with the values that [`material:set`](graphics3d.md#materialsetname-value) takes for each type and the errors that it raises for a wrong name or value. A `Color` hands its numbers over as they are, without turning sRGB into light. A value that the uniform already holds changes nothing. The background shows the new value in the same frame, and the light follows [over the next ones](../3d/environment.md#when-the-light-of-a-sky-shader-follows).

```lua
sky:set('horizon_color', {r = 0.54, g = 0.09, b = 0.15, a = 1})
```

### environment:get(name)

Returns the value of a uniform of the shader of the sky, zero until it is set, or of a texture, `nil` until it is set, in the types that [`material:get`](graphics3d.md#materialgetname) returns.

```lua
local speed = sky:get('band_speed')
```

### The table of an atmosphere

The keys of the `atmosphere` of an environment, whose [guide](../3d/environment.md#the-sky-of-an-atmosphere) explains them. Scatterings and absorptions are the shares of linear red, green and blue light that a meter of the air takes at the sea level, and those of the ozone at 25 kilometers, where its layer is densest.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `airDensity` | number | `1` | The factor of the amount of the gas of the air, 0 or more. |
| `hazeDensity` | number | `1` | The factor of the amount of haze, the dust and the drops low in the air, 0 or more. |
| `ozoneDensity` | number | `1` | The factor of the amount of ozone, 0 or more. |
| `airScattering` | `Vec3` | `(5.802e-6, 13.558e-6, 33.1e-6)` | The light that the gas scatters. |
| `airHeight` | number | `8000` | The meters over which the gas thins out to about a third. |
| `hazeScattering` | `Vec3` | `(3.996e-6, 3.996e-6, 3.996e-6)` | The light that the haze scatters. |
| `hazeAbsorption` | `Vec3` | `(0.444e-6, 0.444e-6, 0.444e-6)` | The light that the haze swallows. |
| `hazeHeight` | number | `1200` | The meters over which the haze thins out to about a third. |
| `hazeAnisotropy` | number | `0.8` | How much the haze throws the light on along its way, from `-0.95` to `0.95`: 0 scatters to every side alike, and values toward `0.95` tighten the glow around the sun. |
| `ozoneAbsorption` | `Vec3` | `(0.65e-6, 1.881e-6, 0.085e-6)` | The light that the ozone swallows. |
| `groundColor` | `Color` | `'#959595'` | The sRGB color of the ground of the planet. |
| `planetRadius` | number | `6360000` | The radius of the planet in meters, 1000 or more. |
| `thickness` | number | `100000` | The height above the sea level at which the air ends, from 100 meters to the `planetRadius`. |
| `seaLevel` | number | `0` | The height of the sea level along the up axis of the world, before its origin moved. |
| `dimsLights` | boolean | `true` | Whether the air dims the light of the sun and the moon on the surfaces of the world. |
| `moonPhases` | boolean | `true` | Whether the sun lights the moon from its side, so the moon shows its [phase](../3d/environment.md#the-phases-of-the-moon) and gives the light of that phase, where the light of the world is the full moon. |
| `aerialPerspective` | boolean | `true` | Whether the air between the eye and the surfaces lies over them, so far hills turn pale and blue. |

### The table of a layer of clouds

The keys of each layer in the `clouds` of an environment, whose [guide](../3d/environment.md#clouds) explains them.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `coverage` | number | `0.45` | The share of the sky that the clouds cover, from 0 to 1. |
| `density` | number | `8` | The optical depth of the thickest part of a cloud, 0 or more. |
| `height` | number | `2000` | The height of the layer over the sea level in meters, above 0 and under the `thickness` of the atmosphere. |
| `size` | number | `2000` | The width of a cloud in meters, 1 or more. |
| `wind` | `Vec2` | `(0, 0)` | The speed of the clouds along the x and the z axis of the world in meters per second. |
| `color` | `Color` | white | The sRGB color that the light of the clouds takes on. |
| `shadow` | number | `1` | The share of the shadow of the clouds that falls on the world, from 0 to 1. |
| `thickness` | number | `0` | How far the clouds rise over the `height`, in meters, or 0 for a flat layer. The [clouds with a body](../3d/environment.md#clouds-with-a-body) of one layer end under the `thickness` of the atmosphere. |
| `erosion` | number | `0.5` | How much the edges of clouds with a body fray, from 0 to 1. |

## Fog3D

A `Fog3D` hides what lies far from the eye behind light of its own, as the [fog guide](../3d/fog.md) explains. A render world takes one in its property [`fog`](graphics3d.md#renderworld3d), and a camera takes one of its own in its property [`fog`](graphics3d.md#camera3d), which wins over the fog of the world. Two values compare equal with `==` when they are the same fog, and a change through one value reaches every world and camera that holds it.

### lighting3d.newFog(options)

Returns a new fog. The table `options` is optional and takes the keys of the properties, each with its default:

```lua
local lighting3d = require('haylen.lighting3d')

world.fog = lighting3d.newFog({color = '#C7D3CF', density = 0.15, heightFalloff = 0.4, scattering = 0.5})
```

### Fog3D properties

Every property reads and writes, and a write takes the checks of `lighting3d.newFog`.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `falloff` | string | `'exponential'` | `'linear'`, `'exponential'` or `'exponentialSquared'`, how the fog hides more with the distance, as the [guide](../3d/fog.md#how-a-fog-closes-with-the-distance) explains. |
| `color` | `Color` | `'#B8C4CF'` | The sRGB color of the light of the fog. |
| `intensity` | number | `1` | The factor of that light, 0 or more, in the units that the exposure of a view takes. |
| `environment` | number | `0` | The share of that light that comes from the environment of the view, from 0 to 1. A view without the ambient light of an environment takes none of it. |
| `density` | number | `0.02` | The share of the light that each meter of an exponential fog takes away, from 0 to 100. |
| `height` | number | `0` | The height in the world, in meters, where the fog is as dense as `density`. |
| `heightFalloff` | number | `0` | The share that the fog thins out by in each meter above that height, from 0 to 100, with 0 for a fog that is the same at any height. |
| `startDistance` | number | `0` | The meters from the eye where the fog starts, 0 or more. |
| `endDistance` | number | `100` | The meters from the eye where a `'linear'` fog hides all that it can. |
| `maxOpacity` | number | `1` | The most that the fog hides, from 0 to 1. |
| `backgroundOpacity` | number | `1` | The share of that over the background of the view, from 0 to 1. |
| `scattering` | number | `0` | The share of the light that the fog scatters, from 0 to 1: that of the sun, and in a `volumetric` fog that of every light. |
| `anisotropy` | number | `0.6` | Where that light goes, from -0.95, back toward the sun, to 0.95, on along its way. |
| `volumetric` | boolean | `false` | Whether the fog shows the shadows, the lamps and the cookies in the light that it scatters, as the [guide](../3d/fog.md#shafts-shadows-and-lamps-in-the-fog) explains. It needs a `scattering` above 0, or an `environment` above 0 with a grid of [light probes](../3d/light-probes.md#the-light-of-a-grid-in-the-fog) in view. |
| `volumetricDistance` | number | `100` | The meters from the eye up to which a `volumetric` fog shows them, above 0. Behind them it glows around the sun alone. |

## LightProfile3D

The distribution of the light of a point light, such as the one of the photometric data of an IES file of LM-63, the file that the makers of lamps publish for each lamp they sell: the share of its brightest intensity that the lamp sends along each direction, as the [lighting guide](../3d/lighting.md#light-profiles) explains. A light takes it as its `profile`, and the `light3d` component of a node takes the path of its file. A profile is a value whose copies share one grid, and two profiles of one reading are `==`.

| Property | Type | Meaning |
| --- | --- | --- |
| `peakIntensity` | number | The intensity of the brightest direction in candela, the candela values of the file times its candela multiplier and its ballast factors. |
| `solidAngle` | number | The sum of the shares of every direction in steradians, so `peakIntensity * solidAngle` is the light that the lamp sends out in all, in lumens. |

### lighting3d.newLightProfile(text, name)

Reads the text of an IES file of LM-63-1995, LM-63-2002 or LM-63-2019 with the photometry of type B or C into a profile, whose `name`, such as the path of the file, the errors name. A text that is no such file raises a sentence that names the file and what is wrong, such as `The IES file "lamps/desk.ies" gives the photometry of type A, which Haylen does not read, so export it with the photometry of type C.` A file of the package loads as a `lightProfile3d` asset as well, with `assets.load(path)`.

```lua
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local storage = require('haylen.storage')

local profile = lighting3d.newLightProfile(storage.readText('downloads/desk.ies'), 'downloads/desk.ies')
local lamp = world:addLight({type = 'point', intensity = profile.peakIntensity, position = m.vec3(0, 2, 0), direction = m.vec3(0, -1, 0), range = 12, profile = profile})
```

### lighting3d.newLightProfileFromSamples(options)

Returns a profile of numbers that the app already has, such as a measurement in a format of its own.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `peakIntensity` | number | required | The intensity of the brightest direction in candela, above 0. Another number raises `The peak intensity of a light profile must be a finite number of candela above 0.`. |
| `samples` | list of numbers or [`FloatBuffer`](collections.md#floatbuffer) | required | The share of the peak along each direction, 1024 numbers from 0 to 1: 64 angles from the direction of the light to its back, each a row of 16 angles around a whole turn from its width axis. |

Another count of samples raises such as `A light profile holds 1024 shares, 16 angles around its direction for each of 64 angles from it, and not 512.`, and shares outside their range, or that are all 0, raise `The shares of a light profile must be numbers from 0 to 1, one above 0 at least.`.

```lua
local samples = {}
for row = 0, 63 do
    for column = 1, 16 do
        samples[row * 16 + column] = row < 32 and 1 or 0
    end
end

local downlight = lighting3d.newLightProfileFromSamples({peakIntensity = 800, samples = samples})
```

### profile:samples()

Returns the shares of the profile as a new `FloatBuffer` in the layout that `lighting3d.newLightProfileFromSamples` takes.

### profile:sample(vertical, horizontal)

Returns the share of `peakIntensity`, from 0 to 1, that the profile sends along a vertical angle from the direction of its light and a horizontal angle around it from its width axis, both in radians, blended between the four nearest directions of its grid as the renderer blends them.

```lua
local straightDown = profile:sample(0, 0)
local sideways = profile:sample(math.pi / 2, 0)
```

## LightHarmonics3D

The light that reaches a point from every side, as the nine spherical harmonics of the first three bands of its radiance in linear light, as the [light probes guide](../3d/light-probes.md#probes-with-light-of-your-own) explains. Two values compare equal with `==` when their colors are the same.

| Property | Type | Meaning |
| --- | --- | --- |
| `colors` | list of nine `Vec3` | The colors of the harmonics in the units of the light, in the order `1`, `y`, `z`, `x`, `xy`, `yz`, `3z² - 1`, `xz` and `x² - y²`. It only reads, and the `ambientHarmonics` of an [`Environment3D`](#environment3d) take it. |

### lighting3d.newLightHarmonics(colors)

Returns the light of the list `colors`, or no light without one. A list of another length raises `The harmonics of a light need a list of nine colors, one for each harmonic of the first three bands.`, and a number that is not finite `The harmonics of a light must be nine colors of finite numbers.`

### harmonics:addLight(direction, radiance, solidAngle)

Adds light that comes from a `direction`, a `Vec3` of any length above 0 toward the light. The `radiance` is its color in linear light, a `Vec3`, and the `solidAngle` the part of the surroundings that it fills in steradians, where the whole sphere is `4 * math.pi`.

### harmonics:add(other, share)

Adds the light of other harmonics times `share`, a number of `1` by default.

### harmonics:rotated(rotation)

Returns the light turned by the `rotation`, a `Quat`, such as from the axes of a grid to those of the world.

### harmonics:illuminance(normal)

Returns the light that falls on a surface that faces the direction `normal`, as a `Vec3` of linear light. A white matte surface sends it divided by `math.pi` to the eye.

```lua
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')

local light = lighting3d.newLightHarmonics()
light:addLight(m.vec3(0, 1, 0), m.vec3(1, 0.9, 0.8), 0.5)
print(light:illuminance(m.vec3(0, 1, 0)).x > light:illuminance(m.vec3(1, 0, 0)).x) -- true

local environment = lighting3d.newEnvironment({ambient = 'harmonics', ambientHarmonics = light.colors})
```

## LightProbes3D

The light of the probes of a grid, which a [`LightProbeGridInstance3D`](graphics3d.md#lightprobegridinstance3d) takes as its `probes` instead of captures of the world. It holds no place and no size, so one value lights grids anywhere. Its copies share their light, and two values compare equal with `==` when they share it.

| Property | Type | Meaning |
| --- | --- | --- |
| `counts` | `Vec3` | The probes along the x, y and z axis of the grid. |
| `weights` | list of numbers | How much the light of each probe counts, from 0 to 1. |

### lighting3d.newLightProbes(options)

Returns the light of the table `options`. An unknown key raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `counts` | `Vec3` | `(2, 2, 2)` | The probes along each axis, whole numbers from 2 to 64. Others raise `The counts of the probes of a grid must be whole numbers from 2 to 64.`, and more than 16384 in all raise `A grid of light probes holds at most 16384 probes.` |
| `harmonics` | list of [`LightHarmonics3D`](#lightharmonics3d) or [`FloatBuffer`](collections.md#floatbuffer) | | The light of each probe along x first, then along z and then along y. A buffer holds 27 numbers for each probe, the red, green and blue of its nine harmonics one after the other. |
| `weights` | list of numbers | `1` for every probe | How much the light of each probe counts, from 0 to 1, such as 0 for a probe inside a wall. |

A count of harmonics that does not fit raises such as `A grid of 2 by 2 by 3 probes takes the light of 12 probes, not of 8.`, a buffer of another length `A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics.`, a count of weights that does not fit such as `A grid of 8 probes takes one weight for each of them, not 7.`, light that is not finite `The light of the probes of a grid must hold finite numbers.` and a weight outside its range `The weights of the probes of a grid must be from 0 to 1.`

```lua
local collections = require('haylen.collections')
local lighting3d = require('haylen.lighting3d')

local numbers = collections.newFloatBuffer(8 * 27)
for probe = 0, 7 do
    numbers[probe * 27 + 1] = 1.5
end

local probes = lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = numbers})
```

### probes:harmonics()

Returns the light of every probe as a new `FloatBuffer` in the layout that `lighting3d.newLightProbes` takes, such as to write it into a file.

### probes:sample(place)

Returns the [`LightHarmonics3D`](#lightharmonics3d) at a `place` of the grid, a `Vec3` from 0 to 1 along each of its axes, blended between the eight probes around it as the renderer blends them. A place outside takes the light of the nearest side, and a place whose probes all weigh 0 takes none. A place that is not finite raises `The place in a grid of light probes must hold finite numbers.`

## TimeOfDay3D

A moment of a day at a place of a planet like the Earth, a value that tells where its sun, its moon and its stars stand, as [the time of day](../3d/environment.md#the-time-of-day) explains. It reads no clock and changes no light. Two moments compare equal with `==` when the values that can be written are the same.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `hour` | number | read and write | The hour by the sun, which stands highest at 12, `12` by default. An hour past 24 belongs to a day after. |
| `day` | number | read and write | The day of the year from 1, the first of January, `80` by default, the equinox of March. |
| `latitude` | number | read and write | The place between the south pole at `-math.pi / 2` and the north pole at `math.pi / 2`, `0.7` by default. |
| `north` | number | read and write | The turn of the north from negative z toward positive x in radians, `0` by default. |
| `moonAge` | number | read and write | The days since the new moon as the day starts, `14` by default. A cycle lasts 29.53 days. |
| `sunDirection` | `Vec3` | read | The direction that the light of the sun travels along, as the `direction` of a directional light takes it. |
| `moonDirection` | `Vec3` | read | The direction that the light of the moon travels along. |
| `starRotation` | `Quat` | read | The turn of the stars, as the `rotation` of an environment takes it. Its y axis points at the pole that they turn around. |

### lighting3d.timeOfDay(options)

Returns a moment. The table `options` is optional and takes the properties that can be written, each with its default.

```lua
local lighting3d = require('haylen.lighting3d')

local time = lighting3d.timeOfDay({hour = 18.5, day = 355, latitude = math.rad(-23)})
sun.direction = time.sunDirection
time.hour = time.hour + 1
print(time.sunDirection.y > 0 and 'Night' or 'Day')
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `lighting3d.newEnvironment`, by the tables of its `gradient`, `atmosphere`, `clouds`, `background` and `ground`, by `lighting3d.newFog`, by `lighting3d.newLightProbes` and by `lighting3d.timeOfDay`. |
| `An environment with a panorama sky needs a flat texture of the panorama, twice as wide as it is tall.` | Raised for a `'panorama'` sky without a flat `texture`. |
| `An environment with a cube sky needs a cube texture of six faces.` | Raised for a `'cube'` sky without a cube `texture`. |
| `An environment with a sky of faces needs six square flat textures of one size, the faces +X, -X, +Y, -Y, +Z and -Z.` | Raised for a `'faces'` sky whose `faces` are missing, not square and flat, or of different sizes. |
| `An environment with the sky of a shader needs the shader of the sky.` | Raised for a `'shader'` sky without a `shader`. |
| `The shader "<shader>" draws no sky. Compile it from a source that includes "haylen/3d/sky3d.glsl".` | Raised for a `shader` that is no sky shader. |
| `The sky shader "<shader>" declares its uniform block "<block>" at binding <binding>, which the library "haylen/3d/sky3d.glsl" keeps for the numbers of the view. Declare the uniform blocks of a sky from binding 2.` | Raised for a sky shader whose own uniform block lies at a binding of the library. |
| `The sky shader "<shader>" declares the multisampled texture "<texture>", which no environment can bind. Declare it as a "texture2D".` | Raised for a sky shader with a multisampled texture. |
| `The sky shader "<shader>" reads the storage buffer "<buffer>", which no environment can bind.` | Raised for a sky shader that reads a storage buffer. |
| `The sky shader "<shader>" reads the parameters of the block "<block>", which only the shaders of surfaces and of views take. Declare the values in a uniform block of its own and set them on the environment.` | Raised when a view first draws a sky shader that reads the parameters of the scene or of the camera. |
| `The "values" of an environment belong to its sky shader. Give it one with the option "shader".` | Raised for `values` without a `shader`. |
| `The environment has no sky shader, so it has no uniforms or textures of its own. Give it a shader with the option "shader".` | Raised by `environment:set` and `environment:get` for an environment without a `shader`. |
| `The light interval of an environment must be a finite number of seconds of at least 0.` | Raised for a `lightInterval` below 0 or not finite. |
| `The faces of an environment need a list of six textures, the faces +X, -X, +Y, -Y, +Z and -Z.` | Raised for `faces` that are not a list of six textures. |
| `The texture of the sky of an environment must hold linear light or colors of sRGB, not colors of Display P3.` | Raised for a `texture` or `faces` of a sky in the colors of Display P3. |
| `The texture of the sky of an environment is filtered, and this device samples the format "<format>" only without filtering. ...` | Raised for a `texture` or `faces` of a sky in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter). |
| `The <option> of an environment must be a finite number of at least 0.` | Raised for an `intensity`, `starIntensity`, `ambientIntensity`, `reflectionIntensity` or background `intensity` below 0 or not finite. |
| `The "<option>" of an environment must be a color of finite numbers.` | Raised for a `color`, an `ambientColor`, a `groundColor` or a color of the `gradient` or the `atmosphere` that is not finite. |
| `The ambient harmonics of an environment need a list of nine vectors, one for each harmonic of the first three bands.` | Raised for `ambientHarmonics` that are not a list of nine `Vec3` values. |
| `The ambient harmonics of an environment must be nine vectors of finite numbers.` | Raised for `ambientHarmonics` with a number that is not finite. |
| `The rotation of an environment and the rotation of its background must be quaternions of length one.` | Raised for a `rotation` of the sky or of the background that is no quaternion of length one. |
| `The blur of the background of an environment must be a number from 0, sharp, to 1, as blurred as the roughest reflection.` | Raised for a background `blur` outside its range. |
| `The sky of a gradient or an atmosphere lies on no ground, since its ground is far away. The ground of a background needs another sky, such as a panorama.` | Raised for a background `ground` with the sky `'gradient'` or `'atmosphere'`. |
| `The center of the ground of a background must be a finite place.` | Raised for a `center` of the ground that is not finite. |
| `The ground of a background needs a radius of at least 1 meter and a height above 0 and under its radius.` | Raised for a `radius` or a `height` of the ground out of its range. |
| `The density of the <part> of an atmosphere must be a finite number of at least 0.` | Raised for an `airDensity`, `hazeDensity` or `ozoneDensity` below 0 or not finite. |
| `The <option> of an atmosphere must be the shares of red, green and blue light from 0 to 1 that a meter takes.` | Raised for an `airScattering`, `hazeScattering`, `hazeAbsorption` or `ozoneAbsorption` with a number outside 0 to 1. |
| `The height of the <part> of an atmosphere must be a finite number of at least 1 meter.` | Raised for an `airHeight` or `hazeHeight` below 1 or not finite. |
| `The haze anisotropy of an atmosphere must be a number from -0.95 to 0.95.` | Raised for a `hazeAnisotropy` outside its range. |
| `The planet radius of an atmosphere must be a finite number of at least 1000 meters.` | Raised for a `planetRadius` below 1000 or not finite. |
| `The thickness of an atmosphere must be a number of meters from 100 to its planet radius.` | Raised for a `thickness` outside its range. |
| `The sea level of an atmosphere must be a finite height in meters.` | Raised for a `seaLevel` that is not finite. |
| `The clouds of an environment need a list of one or two layers, each a table of its options.` | Raised for `clouds` that are an empty or a longer list, or no list. |
| `The layers of clouds of an environment need a sky of the kind "atmosphere", whose air, sun and moon light them.` | Raised for `clouds` with another `sky`. |
| `The "color" of a layer of clouds must be a color of finite numbers.` | Raised for a `color` of a layer that is not finite. |
| `The <option> of a layer of clouds must be a number from 0 to 1.` | Raised for a `coverage`, a `shadow` or an `erosion` outside its range. |
| `The density of a layer of clouds must be a finite number of at least 0.` | Raised for a `density` below 0 or not finite. |
| `The height of a layer of clouds must be a number of meters above 0 and under the thickness of its atmosphere.` | Raised for a `height` outside its range. |
| `The size of the clouds of a layer must be a finite number of at least 1 meter.` | Raised for a `size` below 1 or not finite. |
| `The wind of a layer of clouds must be a finite velocity in meters per second.` | Raised for a `wind` that is not finite. |
| `The thickness of a layer of clouds must be a number of meters of at least 0 whose top lies under the thickness of its atmosphere.` | Raised for a `thickness` outside its range. |
| `An environment takes one layer of clouds with a thickness. Leave the thickness of the other layer at 0, which keeps it flat.` | Raised for two layers with a `thickness`. |
| `The resolution of an environment must be a power of 2 from 16 to 2048, the side of the faces of the cube that its sky bakes into.` | Raised for another `resolution`. |
| `A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.` | Raised when a camera that clears to `'environment'` draws a world without an environment and has none of its own. |
| `The harmonics of a light need a list of nine colors, one for each harmonic of the first three bands.` | Raised by `lighting3d.newLightHarmonics` for a list of another length. |
| `The harmonics of a light must be nine colors of finite numbers.` | Raised by `lighting3d.newLightHarmonics` for a number that is not finite. |
| `The counts of the probes of a grid must be whole numbers from 2 to 64.` | Raised by `lighting3d.newLightProbes` and by the `counts` of a grid of light probes for another number. |
| `A grid of light probes holds at most 16384 probes.` | Raised by the same for more probes in all. |
| `A grid of <x> by <y> by <z> probes takes the light of <count> probes, not of <count>.` | Raised by `lighting3d.newLightProbes` for `harmonics` that do not fit the counts. |
| `A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics.` | Raised by `lighting3d.newLightProbes` for a buffer of another length. |
| `A grid of <count> probes takes one weight for each of them, not <count>.` | Raised by `lighting3d.newLightProbes` for `weights` that do not fit the counts. |
| `The light of the probes of a grid must hold finite numbers.` | Raised by `lighting3d.newLightProbes` for light that is not finite. |
| `The weights of the probes of a grid must be from 0 to 1.` | Raised by `lighting3d.newLightProbes` for a weight outside its range. |
| `The place in a grid of light probes must hold finite numbers.` | Raised by `probes:sample` for a place with a number that is not finite. |
| `The latitude of a time of day must be from -pi / 2, the south pole, to pi / 2, the north pole.` | Raised by `lighting3d.timeOfDay`, the `latitude` of a `TimeOfDay3D` and the `timeOfDay3d` component for a latitude past a pole. |
| `A time of day takes finite numbers.` | Raised by the same for a number that is not finite. |
| `The IES file "<name>" <reason>.` | Raised by `lighting3d.newLightProfile` and a load of a `lightProfile3d` asset for a text that is no IES file that Haylen reads, as [LightProfile3D](#lightprofile3d) explains. |
| `The <option> of a fog must be a number from <least> to <most>.` | Raised for a number of a fog outside its range. |
| `The "color" of a fog must be a color of finite numbers.` | Raised for a `color` that is not finite. |
| `The intensity of a fog must be a finite number of 0 or more.` | Raised for an `intensity` below 0 or not finite. |
| `The height of a fog must be a finite number of meters.` | Raised for a `height` that is not finite. |
| `The start of a fog must be a finite number of meters of 0 or more, and its end a finite number of meters.` | Raised for a `startDistance` below 0 or not finite, or an `endDistance` that is not finite. |
| `The distance of a volumetric fog must be a finite number of meters above 0.` | Raised for a `volumetricDistance` of 0 or less, or one that is not finite. |
| `A linear fog must end farther from the eye than it starts.` | Raised for a `'linear'` fog whose `endDistance` is not past its `startDistance`. |
| `A linear fog is the same at any height. Give a fog that thins out with the height the exponential falloff.` | Raised for a `'linear'` fog with a `heightFalloff` above 0. |
