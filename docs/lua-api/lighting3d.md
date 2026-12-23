# 📖 `haylen.lighting3d`

The module `haylen.lighting3d` makes the environments of 3D worlds and cameras: the sky around a scene, the ambient light and the reflections that it gives the surfaces, and the background that a view shows behind them. It also reads the profiles of real lamps, which the [lights](graphics3d.md#lightinstance3d) of a world shine by. The [environment guide](../3d/environment.md) explains how an environment lights a scene and what a bake costs.

```lua
local lighting3d = require('haylen.lighting3d')
```

## Functions

The module has these functions, which the sections of what they make describe.

| Function | Returns | Section |
| --- | --- | --- |
| [`lighting3d.newEnvironment(options)`](#lighting3dnewenvironmentoptions) | A new environment | [Environment3D](#environment3d) |
| [`lighting3d.newLightProfile(text, name)`](#lighting3dnewlightprofiletext-name) | A new light profile | [LightProfile3D](#lightprofile3d) |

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
    sky = 'procedural',
    procedural = {sunDirection = m.vec3(-0.4, -0.5, -0.77), sunIntensity = 48},
    ambient = 'sky',
    background = {blur = 0.2},
})
```

### Environment3D properties

Every property reads and writes, and a write takes the checks of `lighting3d.newEnvironment`.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `sky` | string | `'color'` | `'color'`, `'panorama'`, `'cube'`, `'faces'`, `'procedural'`, `'studio'` or `'debug'`, the source of the sky, as the [guide](../3d/environment.md#skies) explains. |
| `color` | `Color` | `'#8C9AA8'` | The sRGB color of a `'color'` sky. |
| `texture` | `Texture` or `nil` | `nil` | The flat panorama of a `'panorama'` sky, twice as wide as it is tall, or the cube of a `'cube'` sky. |
| `faces` | list of six `Texture` or `nil` | `nil` | The six square flat textures of one size of a `'faces'` sky, in the order +X, -X, +Y, -Y, +Z and -Z, each what a camera at the middle of the cube sees along the axis of its face with a field of view of 90 degrees, such as the faces that [`graphics3d.captureSkyAsync`](graphics3d.md#graphics3dcaptureskyasyncworld-camera-environment-options) draws. `nil` takes them away. |
| `procedural` | table | the defaults of its keys | The procedural sky, which reads and writes as one table: `sunDirection`, a `Vec3` of the way the light of the sun travels, `(-0.3, -0.6, -0.74)` by default, `sunRadius`, the angular radius of the sun in radians, `0.0047` by default, `sunIntensity`, the light of the sun, `64` by default, and the sRGB colors `zenithColor`, `'#3A6FB4'`, `horizonColor`, `'#C9DCEB'`, and `groundColor`, `'#5A5148'`. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `intensity` | number | `1` | The factor of the light of the sky, 0 or more. |
| `rotation` | `Quat` | identity | The rotation of the whole sky, a quaternion of length one, which turns its ambient light and its reflections with it. |
| `ambient` | string | `'sky'` | `'sky'`, `'color'`, `'hemisphere'` or `'harmonics'`, where the ambient light comes from, as the [guide](../3d/environment.md#ambient-light) explains. |
| `ambientColor` | `Color` | white | The sRGB color of a `'color'` ambient light, and the color above of a `'hemisphere'` one. |
| `groundColor` | `Color` | black | The sRGB color below of a `'hemisphere'` ambient light. |
| `ambientHarmonics` | list of `Vec3` | nine zero vectors | The nine spherical harmonics of the radiance of a `'harmonics'` ambient light in linear light, in the order of their bands and in the units of the sky. |
| `ambientIntensity` | number | `1` | The factor of the ambient light, 0 or more. |
| `reflectionIntensity` | number | `1` | The factor of the reflection of the sky in the surfaces, 0 or more. |
| `background` | table | `blur` of `0`, `intensity` of `1` and `rotation` of the identity | The background, which reads and writes as one table: `blur`, from `0`, sharp, to `1`, as blurred as the roughest reflection, `intensity`, the factor of its light, and `rotation`, a quaternion of length one that turns the background before the rotation of the sky turns it. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `resolution` | integer | `256` | The side in pixels of the faces of the cube that the sky bakes into, a power of 2 from 16 to 2048. |

## LightProfile3D

The distribution of the light of a point light, read from the photometric data of an IES file of LM-63, the file that the makers of lamps publish for each lamp they sell: the share of its brightest intensity that the lamp sends along each direction, as the [lighting guide](../3d/lighting.md#light-profiles) explains. A light takes it as its `profile`, and the `light3d` component of a node takes the path of its file. A profile is a value whose copies share one grid, and two profiles of one reading are `==`.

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

### profile:sample(vertical, horizontal)

Returns the share of `peakIntensity`, from 0 to 1, that the profile sends along a vertical angle from the direction of its light and a horizontal angle around it from its width axis, both in radians, blended between the four nearest directions of its grid as the renderer blends them.

```lua
local straightDown = profile:sample(0, 0)
local sideways = profile:sample(math.pi / 2, 0)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `lighting3d.newEnvironment` and by the tables of `procedural` and `background`. |
| `An environment with a panorama sky needs a flat texture of the panorama, twice as wide as it is tall.` | Raised for a `'panorama'` sky without a flat `texture`. |
| `An environment with a cube sky needs a cube texture of six faces.` | Raised for a `'cube'` sky without a cube `texture`. |
| `An environment with a sky of faces needs six square flat textures of one size, the faces +X, -X, +Y, -Y, +Z and -Z.` | Raised for a `'faces'` sky whose `faces` are missing, not square and flat, or of different sizes. |
| `The faces of an environment need a list of six textures, the faces +X, -X, +Y, -Y, +Z and -Z.` | Raised for `faces` that are not a list of six textures. |
| `The texture of the sky of an environment must hold linear light or colors of sRGB, not colors of Display P3.` | Raised for a `texture` or `faces` of a sky in the colors of Display P3. |
| `The texture of the sky of an environment is filtered, and this device samples the format "<format>" only without filtering. ...` | Raised for a `texture` or `faces` of a sky in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter). |
| `The <option> of an environment must be a finite number of at least 0.` | Raised for an `intensity`, `ambientIntensity`, `reflectionIntensity`, background `intensity` or `sunIntensity` below 0 or not finite. |
| `The ambient harmonics of an environment need a list of nine vectors, one for each harmonic of the first three bands.` | Raised for `ambientHarmonics` that are not a list of nine `Vec3` values. |
| `The ambient harmonics of an environment must be nine vectors of finite numbers.` | Raised for `ambientHarmonics` with a number that is not finite. |
| `The rotation of an environment and the rotation of its background must be quaternions of length one.` | Raised for a `rotation` of the sky or of the background that is no quaternion of length one. |
| `The blur of the background of an environment must be a number from 0, sharp, to 1, as blurred as the roughest reflection.` | Raised for a background `blur` outside its range. |
| `The sun direction of an environment must be a finite direction with a length, the way its light travels.` | Raised for a `sunDirection` of no length. |
| `The sun radius of an environment must be an angle above 0 and up to 0.5 radians.` | Raised for a `sunRadius` outside its range. |
| `The resolution of an environment must be a power of 2 from 16 to 2048, the side of the faces of the cube that its sky bakes into.` | Raised for another `resolution`. |
| `A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.` | Raised when a camera that clears to `'environment'` draws a world without an environment and has none of its own. |
| `The IES file "<name>" <reason>.` | Raised by `lighting3d.newLightProfile` and a load of a `lightProfile3d` asset for a text that is no IES file that Haylen reads, as [LightProfile3D](#lightprofile3d) explains. |
