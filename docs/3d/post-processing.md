# 🎞️ 3D post-processing

This guide explains what a view of 3D does with its image after its surfaces drew, and the effects that read the surfaces of the screen: the exposure that follows the light, the tone mapping that brings bright light to the display, the grading of colors, the effects of a lens such as bloom, depth of field and motion blur, the materials of an app that run on the image, and ambient occlusion, contact shadows, reflections and bounced light of the screen. A camera names what its views run, so two views of one world can look different. The [rendering guide](rendering.md) explains the passes before these steps, with the antialiasing and the resolution of a view, and the [`haylen.graphics3d` reference](../lua-api/graphics3d.md#camera3d) lists the options of a camera.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({
    autoExposure = {},
    post = {toneMapping = 'agx'},
    effects = {'ambientOcclusion', 'contactShadows'},
})
```

## Automatic exposure

A camera with an `autoExposure` adapts its exposure to its scene, the way an eye adapts as it walks from the sun into a cellar. Every frame, the view measures the average light of its image in stops, the base 2 logarithm of the luminance of each pixel averaged over the view, and moves its exposure toward the one that takes that average to middle gray, a linear light of 0.18, plus the `compensation` of the camera in stops. It moves at most `speedUp` stops each second toward a brighter image and `speedDown` stops each second toward a darker one, in the real time of the frame, so a paused game still adapts, and it stays within `minStops` and `maxStops` of the `exposure` of the camera, or of its physical exposure. The first frame of a view takes its exposure at once.

The exposure of the camera still sets the light that the view draws in, which the image holds in half floats. A program stops the light it writes at 32256, half of what the smallest format of a view holds, so the light of two such surfaces, one added over the other, still fits, while the light of three or more over one pixel can pass what the image holds. A scene lit in physical units, such as a sun of 100000 lux, takes a physical camera or an `exposure` that brings its light into that range, and the automatic exposure adapts around it. The view measures its light and moves its exposure on the GPU, in four small passes after it draws, so nothing waits for the GPU. A device that draws 3D views without half floats, as the [view images](rendering.md#light-and-color) say, keeps the exposure of the camera and says so once in the log. An app that redraws only on change keeps drawing while a view adapts.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({autoExposure = {minStops = -3, maxStops = 5, compensation = 0.5}})
```

## Tone mapping

Light has no top, while a screen shows colors from black to white. The tone mapping of a camera is the curve that takes the light of its view, after the exposure, to the colors of the screen, as the last step of the view before its image covers the destination. Without a curve, every light above 1 clips to the same flat color, so a surface lit far above white loses its shading and ends in a hard edge where its light falls below 1, near the line between its lit and its dark side. A curve rolls bright light off toward white, so the shading of such a surface fades across it.

The `toneMapping` of the [`post`](../lua-api/graphics3d.md#the-post-chain) of a camera picks the curve:

- `'agx'`, the default, keeps the hues of dim and middle light and rolls bright light smoothly toward white, so a bright colored light turns paler rather than more saturated, as film and the eye see it. Its `agxLook` grades it further: `'base'` as it is, `'punchy'` with more contrast and saturation, and `'golden'` with warm highlights and calmer colors.
- `'aces'` gives more contrast and warmer, more saturated highlights, the look of many films and games.
- `'reinhard'` compresses each channel of the light so that the `whitePoint` of the post chain, 4 by default, reaches white, a soft and even curve that rolls bright colors toward white. It clips the light above the white point, so the white point is the brightest light that the view keeps.
- `'cineon'` follows the curve of a film print, with deep shadows and soft highlights.
- `'neutral'` keeps every base color under a light of 1 as it is and compresses only the light above, for products and catalogs whose colors must match their samples.
- `'none'` keeps exact colors, for an unlit view whose colors and background must match the colors of the app around it. It clips the light at 1, unless the view writes `linear` colors, which keep the light above 1 for a render target of floats.

The clear color of a view lies behind its surfaces in the same light, so the curve takes it too, and a camera whose background must match the color of the app around it takes `'none'`. A surface whose colors must show as they are written inside a toned view, such as a label, a screen or a marker of an interface in the world, takes a material without tone mapping, as [Surfaces without tone mapping](#surfaces-without-tone-mapping) explains. The UI and the canvases of 2D keep their exact colors over and under the views, unless a canvas of 2D asks for a curve of its own with its [`toneMapping`](../2d/graphics.md#high-dynamic-range), which takes the same curves from the shader library of graphics.

### Surfaces without tone mapping

A material whose `toneMapped` is `false` keeps its light out of the exposure, the grading and the curve of its view. Its surfaces draw after every other surface of the view, in the order of their queues, into a layer of their own in the pass `haylen-untoned3d-pass`, and the output of the view lays that layer over the toned image by its alpha, in the colors of the output. An unlit base color of `#E8402A` thus shows as `#E8402A` whatever the camera does to the rest of the view, as the labels, screens and markers of an interface in the world need. A view that shows such a surface draws its whole size twice more, once for the layer and, with several samples, once to resolve it, however many surfaces share it, so a name tag that needs no exact color keeps its tone mapping.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

-- A sign whose red stays the red of the brand under any exposure and curve.
local sign = graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#E8402A'), toneMapped = false})
```

Such a surface still tests and writes the depth of the view, so the surfaces in front of it hide it and it hides the surfaces behind it. It takes no effect of the screen, no effect of the post chain, such as bloom or depth of field, and no jitter, the small shift of each frame that the [antialiasing](rendering.md#antialiasing) gathers, so its edges hold still while the antialiasing gathers frames and it stays out of the reactive mask of an upscaler, and the output filters its layer where the view scales its resolution. A lit surface without tone mapping takes the light of its world without the exposure, so it suits the lights of a scene in the units of the screen, and a material without tone mapping lets no light through, so a transmission above 0 raises `A material without tone mapping draws after the light of its view, so no light passes through it. Turn on its tone mapping, or set its transmission to 0.`. A view that draws such surfaces draws each eye of a pair of eyes in a pass of its own.

### Displays of high dynamic range

A display of high dynamic range shows light brighter than the white of standard content, such as the sun, a lamp or a glowing sign, up to its headroom, the brightest light it shows as a multiple of that white, which [`haylen.display`](../lua-api/display.md) tells. An app asks for a window of extended range with `window.dynamicRange` of `haylen.json`, and where the GPU device makes swapchains of extended range, as the [RHI guide](../graphics/rhi.md#extended-range) lists, each curve takes the light of a view on the screen up to the headroom of the display of the window instead of up to white. Every curve keeps the darks and middle gray where standard range puts them and gives the room up to the headroom to the bright light, so a scene looks the same on both kinds of display and only its highlights shine brighter. `'agx'` keeps the shape of its curve over the range of the display, so its middle gray moves by a few hundredths at most. `'aces'` and `'cineon'` scale the light so middle gray reaches the same color. `'reinhard'` takes the white point to the headroom. `'neutral'` keeps the light below 0.76 and compresses the light above it toward the headroom. `'none'` clips the light at the headroom. Views of render targets and captures keep the standard range, since a texture holds colors up to white. The grading after the curve keeps the colors above white, and a color table grades the colors up to white and keeps how far a color lies above it.

```json
{
    "window": {
        "dynamicRange": "extended"
    }
}
```

### Tone mappings of an app

Every curve above is a tone mapping that the renderer adds under its name, and an app or a plugin adds its own the same way with [`graphics3d.addToneMapping`](../lua-api/graphics3d.md#graphics3daddtonemappingname-shader-options). A tone mapping is a shader source under `content/shaders/` that includes `haylen/3d/output3d.glsl` of the shader library and defines one function, `vec3 haylen_tone_map(vec3 light)`, between its two blocks. The function takes light without channels below 0, after the exposure and the grading, in the primaries of the output color space of the camera, which are the red, the green and the blue that the three channels stand for, and returns linear colors of the output from 0 to the peak of the display, the first number of `display`, which is 1 on standard range and the headroom of the display for a view on the screen of a window of extended range, so a curve that returns colors up to 1 shows standard range on every display. The output does everything else: it fits the light into the gamut of the output, clamps what the curve returns to the peak, encodes it with the curve of sRGB and runs the grading after the curve. The four numbers of `toneSettings` of the post chain of the camera reach the function as `tone_settings`, and the library also offers the curves of the engine and `haylen_to_output` and `haylen_from_output`, which move light between the primaries of sRGB and those of the output for a curve that works in primaries of its own.

```glsl
// The file `content/shaders/soft-tone.glsl`.
@include haylen/3d/output3d.glsl

@fs soft_fs
@include_block haylen_output3d_fragment

vec3 haylen_tone_map(vec3 light) {
    return 1.0 - exp(-light * tone_settings.x);
}

@include_block haylen_output3d_main
@end

@program soft haylen_output3d_vs soft_fs
```

The tooling compiles such a source into the thirty-two programs of a tone mapping, sixteen of them for the layers of a pair of eyes that an app without `stereoViews` leaves out, as the [shader guide](../graphics/shaders.md#compiling) explains, and the app adds it before a camera names it:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'))
local camera = graphics3d.newCamera({post = {toneMapping = 'soft', toneSettings = m.vec4(1.5, 0, 0, 0)}})
```

A C++ plugin adds a shader the same way through `Renderer3D::addToneMapping`, so a tone mapping of a plugin reaches every view as a curve of the engine does.

## Color grading

The `grading` of the post chain of a camera changes the colors of its view around its curve, and its defaults change nothing, so a camera without a grading keeps its colors exactly. Before the curve, it works on the light of the view:

- `temperature`, in kelvin from 1667 to 25000, is the white balance of a camera: it gives the light of that color temperature the color of light of 6504 kelvin, close to the white of sRGB. A scene under warm lamps of 3200 kelvin takes `temperature = 3200` to look neutral, and a lower temperature than the light of the scene makes the view warmer.
- `tint`, from -1 to 1, moves the balance from green to magenta.
- `hue` turns every color around the gray axis, in radians.
- `saturation` scales how far each color lies from the gray of its luminance, 0 for gray and above 1 for stronger colors.
- `contrast` scales how many stops each light lies from middle gray, so a value above 1 deepens the darks and lifts the lights.

After the curve, it works on the colors of the screen, which a person sees:

- `brightness` scales the colors.
- `lift` raises the darks, `gamma` bends the middle tones and `gain` scales the lights, each a `Vec3` for red, green and blue, as the wheels of a grading tool do.
- `lut` is a color table, the last step, which takes every color of the screen to the color that a grading tool chose for it and blends between its steps. The asset type `colorLut` reads it from a `.cube` file of Adobe or DaVinci Resolve, a `.3dl` file of Autodesk or a strip of tiles in an image, as the [assets reference](../lua-api/assets.md) describes, and `lutStrength`, from 0 to 1, mixes it with the colors before it. A grading tool makes such a table from a capture of the view with a neutral table, so the look of a film or a game transfers to the app at once.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({post = {toneMapping = 'agx', agxLook = 'punchy'}})
camera.post = {agxLook = 'punchy', grading = {temperature = 5200, saturation = 1.1, contrast = 1.05, lift = m.vec3(0.02, 0.01, 0.03)}}
local film = graphics3d.newCamera({post = {grading = {lut = assets.load('looks/film.cube'), lutStrength = 0.8}}})
local soft = graphics3d.newCamera({post = {toneMapping = 'reinhard', whitePoint = 6}})
```

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), exposure = 0.8})
camera.post = {toneMapping = 'aces'}
local swatches = graphics3d.newCamera({post = {toneMapping = 'none'}})
```

## Effects of the lens

An effect of the lens runs on the light of a view after its antialiasing, before its tone mapping, such as the glow of bright light, the blur of a lens out of focus or the blur of motion. The `effects` of the [`post`](../lua-api/graphics3d.md#the-post-chain) of a camera name the effects that its views run, in order, each on the light that the one before left, so a depth of field before the bloom blurs the glow with the rest of the image. The automatic exposure of a view measures its light before them, so a glow never darkens the view. An effect of the scene, such as the light shafts, which is light that the air of the scene scatters, runs on the light of the view before its antialiasing instead, so the antialiasing gathers its edges over the jitter of the frames as it gathers the edges of the surfaces, and the automatic exposure measures it. The view runs the effects of the scene that its camera names first, in their order, and then those of the lens. Two more stages run after the tone mapping, on colors of the display: the [stylized effects](#stylized-effects) and the [post materials](#post-materials) of an app run there, such as scanlines or the palette of an old screen. The built-in effects of the lens are `'bloom'`, `'lensFlares'`, `'lightShafts'`, `'depthOfField'`, `'motionBlur'`, `'radialBlur'` and `'lens'`, and every one takes options of its own through its constructor, as the [reference](../lua-api/graphics3d.md#bloom3d) lists.

### Settings of each camera

One effect serves every camera that names it, and each camera may give it settings of its own in its `post`, under the name of the effect, so a close view and a map view share one bloom with a glow of their own. The settings are the options of the class of the effect, such as those of `graphics3d.newBloom` for `'bloom'`, and the effect draws the views of that camera with them in place of its own options, while a camera that gives none leaves the effect with its own. The effect checks the settings when the camera takes them, so a wrong value fails at once with the name of the effect.

```lua
local graphics3d = require('haylen.graphics3d')

local close = graphics3d.newCamera({post = {effects = {'bloom', 'lens'}, bloom = {intensity = 0.12, threshold = 1}, lens = {vignette = 0.4}}})
local map = graphics3d.newCamera({post = {effects = {'bloom'}, bloom = {intensity = 0.02}}})
```

### Bloom

Bloom is the glow that bright light spreads around itself as it scatters in a lens and in the eye, so a lamp, the sun on water or an emissive surface far above white glows past its edges. The renderer shrinks the light of the view through a chain of images, each half the size of the one before, and spreads each back over the one before, so the glow reaches far with few lookups. The first step reads thirteen points that overlap and weighs each group of points by the inverse of its brightness, so a single very bright pixel does not shimmer as it moves. By default bloom has no threshold, so every light glows by the same small share, as a real lens does, and only light far above white glows visibly. A `threshold` keeps the light under it from glowing, with a soft `knee`, for a look where only the brightest parts glow. A `dirt` image adds the specks of a dirty lens where the glow passes.

```lua
local graphics3d = require('haylen.graphics3d')

camera.post = {effects = {'bloom'}}

-- A stronger glow of the light above white only.
local neon = graphics3d.newBloom({intensity = 0.15, threshold = 1, knee = 0.3})
graphics3d.addPostEffect('neon', neon, {owner = self})
camera.post = {effects = {'neon'}}
```

An emissive material glows once its `emissiveStrength` takes it far above white after the exposure, so a sign of strength 20 under an exposure of 1 glows while a lamp shade of strength 2 barely does. Bloom needs images of half floats that the device draws into, blends and filters, and a view on a device without them shows its light without the glow, which the log says once.

### Lens flares

A lens flare is the glow, the rings and the spots that a bright light scatters inside a lens of several glasses. They lie along the line from the light through the middle of the view and move as the light moves. Each light that asks for a flare with `lensFlare` shows one when the camera names `lensFlares`. Each element of a flare lies on that line by its `distance`, 0 at the light, 1 at the middle of the view and 2 at the mirror of the light, and has a `size` as a share of the height of the view, a `color` and an optional `image`, or a soft disc without one. The flare takes the color of the light and is as bright as the light that reaches the camera: the illuminance of a directional light, and the intensity of a point or spot light over the square of its distance, inside the cone of a spot light. A pass of one texel for each light reads the depth of the view at 25 points around the light, within the `occlusionRadius` in pixels, and the flare fades by the share of them where a surface lies in front of the light, so a light fades out as a surface slides in front of it.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -0.4, -1), lensFlare = true})
camera.post = {effects = {'bloom', 'lensFlares'}}

-- A flare of three elements whose ghosts take an image of the app.
local ghosts = graphics3d.newLensFlares({intensity = 0.5, elements = {
    {distance = 0, size = 0.15, color = m.color(1, 0.9, 0.7, 1)},
    {distance = 0.8, size = 0.05, image = assets.texture('images/ring.png')},
    {distance = 1.6, size = 0.1, color = m.color(0.4, 0.6, 1, 1)},
}})
graphics3d.addPostEffect('ghosts', ghosts, {owner = self})
```

The flares of a view take three passes: the pass that measures what the view sees of each light, the pass of the elements and the pass that adds them to the light of the view. They draw into an image of half floats that the device draws into and blends, and a view on a device without it shows its light without them, which the log says once.

### Light shafts

Light shafts are the rays that a bright light casts through a dusty or hazy air past the edges of what hides it, such as the sun through the gaps of a colonnade or the leaves of a forest. Each light that asks for shafts with `lightShafts` casts them when the camera names `lightShafts`. The open sky around the light glows, from the place of the light out to a `radius` as a share of the height of the view: for a directional light where no surface drew, and for a point or spot light where the surfaces lie past the light. Each pixel gathers that glow along the line toward the light, so the gaps between surfaces in front of the glow cast rays that fan out from the light. The glow that a pixel gathers weighs less the nearer to the light it lies, down to about a twentieth at a share of the way, its `length`, so a shorter length ends the shafts closer to the light. The weight fades smoothly instead of stopping at that share, so the edge of a surface near the light never ends the shafts in a hard band. The shafts take the color of the light and are as bright as the light that reaches the camera, as the lens flares are, times their `intensity`. They draw at half the size of the view, and the glow spreads toward the light in three passes of eight lookups. Each lookup lies nearer to the light than the one before by the same share of the distance that is left, and each step of a pass spans the eight lookups of the pass before, so each pixel gathers the glow at 512 places with 24 lookups that follow each other without gaps, near the light and far from it. Each light that casts shafts costs four passes of half the size of the view, and the shafts of every light join the view in one more pass. The shafts are an effect of the scene, so they join the light of the view before its antialiasing, which gathers the edges of their glow with the jitter of its frames, and the shafts of a still view keep their place.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.2, -0.15, 1), lightShafts = true})
camera.post = {effects = {'lightShafts'}}

-- Long shafts from a wide glow around the light.
local golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
graphics3d.addPostEffect('goldenShafts', golden, {owner = self})
camera.post = {effects = {'goldenShafts'}}
```

The shafts draw into images of half floats that the device draws into, blends and filters, and a view on a device without them shows its light without them, which the log says once.

### Depth of field

A depth of field keeps sharp what lies at the distance of focus and blurs what lies in front of it and behind it, as a lens with a wide aperture does, so a portrait draws the eye to the subject. Its `mode` picks what decides the blur of each pixel:

- `'distance'` keeps sharp a band of `focusRange` meters on each side of `focusDistance`, and the blur grows to `maxBlur` over `nearTransition` meters in front of the band and `farTransition` meters behind it, which is easy to tune for a game.
- `'physical'` measures the blur from the lens, the aperture and the sensor of the [physical camera](cameras.md#physical-cameras) of the view focused at `focusDistance`, so a wide aperture blurs more and a long lens blurs more, as a real camera does.
- `'tiltShift'` keeps sharp a band across the image and blurs above and below it, whatever the depth, which makes a city or a board look like a small model.

The effect reads the depth of the view to find the blur of each pixel, gathers the light at half the size of the view and lays it over the light, with a bounded number of lookups for each pixel, so its cost follows the size of the view and wide blurs cost more than small ones only up to that bound. A bright point out of focus spreads into a disc of light, or into the shape of an aperture of `blades` blades, as the bokeh of a real lens does. The gather keeps what lies behind the focus apart from what lies in front of it. A surface in focus keeps its edge against a blurred background and gives it none of its light, so no halo shows around a subject, and a blurred surface in front spreads over what lies behind it. To keep a subject in focus, set `focusDistance` to its distance from the camera in each frame.

```lua
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local portrait = graphics3d.newDepthOfField({mode = 'physical', blades = 6})
graphics3d.addPostEffect('portrait', portrait, {owner = self})
camera.physical = {focalLength = 85, aperture = 1.8}
camera.post = {effects = {'portrait', 'bloom'}}

scene.push({
    update = function(self, dt)
        portrait.focusDistance = (subject.worldPosition - camera.position):length()
    end,
})
```

### Motion blur

Motion blur spreads each pixel along the motion of what it shows since the frame before, as a camera whose shutter stays open while things move does, so fast motion reads as smooth instead of as a row of sharp copies. It reads the motion of each pixel from the G-buffer, which the renderer measures from the matrices of the camera and of each instance in both frames, and from the turn of the sky where no surface draws, so each object blurs by its own speed, a flag blurs by the [motion of its vertices](meshes.md#motion-of-the-vertices), a car smears past its outline over the road under it while the road stays sharp, a subject that the camera follows keeps its edge against a background that rushes by, and a turn of the camera blurs the whole view. Three small passes find the longest motion in each tile of the view, so a place where nothing moves keeps its light as it is and costs one lookup of its tile, a place whose pixels all move alike takes `samples` lookups of the light, and only the places where something moves past something else also read the depth and the motion of each lookup, to tell which of the two lies in front. There a pixel takes `samples` lookups along its own motion and as many along the fastest motion around it, for what passes over it, so two things that cross each other each smear along their own way. The `intensity` is the share of a frame that the shutter stays open, and `maxLength` bounds how far a pixel blurs, so a very fast motion never smears a pixel across the view. A cut of the camera with `camera:cut()` drops the motion of the camera in the frame after it, so a jump of the camera to another shot never blurs the whole view. The motion needs an image of half floats that the device draws into, and a view on a device without it shows what moves sharp, which the log says once.

```lua
local graphics3d = require('haylen.graphics3d')

camera.post = {effects = {'motionBlur', 'bloom'}}
```

### Radial blur

A radial blur blurs the image around a point without reading the depth or the motion. The mode `'zoom'` blurs toward the `center`, as a camera that rushes forward does, for a boost of speed or a jump into hyperspace, and `'spin'` blurs around it, for a spin or a dizzy hit. Its cost is one pass of `samples` lookups for each pixel, and a `strength` of 0 skips the pass, so an app keeps the effect named and raises the strength only while it wants the blur.

```lua
local graphics3d = require('haylen.graphics3d')

local spin = graphics3d.newRadialBlur({mode = 'spin', strength = 0})
graphics3d.addPostEffect('spin', spin, {owner = self})
camera.post = {effects = {'spin'}}

local function hit()
    spin.strength = 0.3
end
```

### Lens

The lens adds the marks that a real lens and film leave on the image, in one pass: `distortion` bends the image, below 0 bulging it out as a wide lens does and above 0 pinching it in as a long lens does, while the image always fills the view, `chromaticAberration` splits the colors toward the corners, `sharpen` sharpens the edges that the antialiasing softened, a `vignette` darkens the corners with its `vignetteSmoothness` and `vignetteRoundness`, and `grain` adds the grain of film of `grainSize` pixels. The built-in `'lens'` changes nothing, so an app makes its own with `graphics3d.newLens`. The grain changes in every frame, so while it shows, the renderer keeps an app that redraws on change drawing.

```lua
local graphics3d = require('haylen.graphics3d')

local film = graphics3d.newLens({distortion = -0.1, chromaticAberration = 0.005, vignette = 0.5, vignetteRoundness = 1, grain = 0.1})
graphics3d.addPostEffect('film', film, {owner = self})
camera.post = {effects = {'bloom', 'film'}}
```

### Stylized effects

These effects change the look of a view as a whole: a drawing, a print, an old screen or an old film. A camera names them in its `effects` like any other, and gives them its own options under their names. Each one has a class with a constructor in the [reference](../lua-api/graphics3d.md#edgelines3d).

| Name | What a view shows | Stage |
| --- | --- | --- |
| `'afterimage'` | Bright things leave a trail as they move. | `'display'` |
| `'ascii'` | Text, a character for each cell. | `'output'` |
| `'blur'` | The whole image blurred. | `'display'` |
| `'colorLook'` | The colors of an old or a treated film, and a fade. | `'output'` |
| `'crt'` | The lines, the phosphors and the glass of a tube. | `'output'` |
| `'edgeLines'` | The lines of a drawing. | `'scene'` |
| `'eyeDome'` | A soft shade behind every edge, which shows the shape of a [cloud of points](point-clouds.md#light-and-shape) without normals. | `'scene'` |
| `'glitch'` | The faults of a broken signal. | `'output'` |
| `'halftone'` | The dots of a print. | `'output'` |
| `'mirror'` | One half twice, or a kaleidoscope. | `'display'` |
| `'pixelation'` | Square cells with outlines one cell wide. | `'display'` |
| `'posterize'` | A few steps of each color, with a dither. | `'output'` |

The effects of a stage run in the order that the camera names them, and the stages run in the order scene, lens, display and output. So a retro look names `'pixelation'`, `'posterize'` and `'crt'` in this order. Every size is in points of the screen, so a pattern looks the same on a phone and on a desktop display, and it joins across the tiles of a large [capture](rendering.md#captures).

### Edge lines

The edge lines draw a line wherever the view changes: where a surface ends in front of another, where a surface folds, where one mesh instance meets the next and, with `brightness`, where a color changes. A line lies on the nearer surface, so it keeps its width and does not cover what lies behind. With a `background`, the lines stand on a paper of their own, as in a technical drawing.

```lua
local graphics3d = require('haylen.graphics3d')

-- A cartoon keeps the colors of its surfaces under the lines.
camera.post = {effects = {'edgeLines'}, edgeLines = {width = 2, normal = 0.8}}

-- A drawing on paper shows the lines alone.
camera.post = {effects = {'edgeLines'}, edgeLines = {color = '#FF22304A', background = '#FFF6F1E3', width = 1.5}}
```

A line of one chosen object is an [outline](rendering.md#outlines), and a line that belongs to a material is a [contour](materials.md#contours). The edge lines, the pixelation and the eye-dome lighting read the thin G-buffer of the view, so an app that lists `graphics3d.features` keeps `screenEffects` for them. A surface shader without a G-buffer of its own, such as one that draws raw colors, takes no line between its instances.

### Looks of old screens and prints

The pixelation shows the view in square cells and outlines its shapes: a cell darkens at a silhouette and brightens at a crease, as an artist does by hand. The posterization rounds each color to a few steps, and its dither hides the steps in a pattern. The tube adds the lines of the beam, the stripes of the phosphors and the bulge of the glass. The halftone prints the view in the four inks of a press or in one ink on paper. The characters write it as text, with the ten characters of the engine or a strip of glyphs of the app.

```lua
local graphics3d = require('haylen.graphics3d')

camera.post = {
    effects = {'pixelation', 'posterize', 'crt'},
    pixelation = {size = 4},
    posterize = {levels = 6, size = 4},
    crt = {lineHeight = 4, curvature = 0.08},
}
```

The surfaces of an old console go one step further. The surface shader [`'retro'`](surfaces.md#surfaces-of-the-engine) lands the vertices of a mesh on a coarse grid of the view, so its edges tremble, and draws its texture without perspective, so it swims.

### Looks of film

The color look treats the colors that the view writes. The look `'sepia'` is an old photograph, `'bleachBypass'` is a film that kept its silver, with hard contrast and pale colors, `'colorize'` shows the tones of one color, and `'twoStrip'` shows the orange reds and blue greens of the first films of color. The color `fade` covers the view by its alpha, so a tween of it fades a scene out.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local film = graphics3d.newColorLook({look = 'twoStrip'})
graphics3d.addPostEffect('film', film, {owner = self})
camera.post = {effects = {'film'}}

local function fadeOut(share)
    film.fade = m.color(0, 0, 0, share)
end
```

The saturation, the contrast, the tint and the color table of a view are its [grading](#color-grading), and the vignette and the grain belong to the [lens](#lens).

### Moments of a game

The glitch breaks the signal for a moment, such as for a hit on a robot or a camera that loses its feed. The afterimage leaves a trail, such as for a dream or a slow motion. The mirror shows one half twice or turns the view into a kaleidoscope. An app keeps the effect named and moves its options. At strength 0 an effect of the engine changes nothing, so a view on the screen draws no pass for it, and its programs still compile before the view first shows.

```lua
local graphics3d = require('haylen.graphics3d')

local signal = graphics3d.newGlitch({strength = 0})
graphics3d.addPostEffect('signal', signal, {owner = self})
camera.post = {effects = {'signal'}}

local function hit()
    signal.strength = 0.8
end
```

While a glitch moves, and while a trail fades, the renderer keeps an app that redraws on change drawing.

### Blur

The blur covers the whole view, such as behind a menu that opens over the game. The mode `'gaussian'` looks like a lens out of focus, `'box'` is even, and `'bilateral'` smooths the surfaces and keeps the edges, as a painting does. It runs in two passes, along the rows and then along the columns, with at most 33 lookups for each pixel in each pass, whatever the `radius`. To blur by the distance to the camera, use the [depth of field](#depth-of-field).

```lua
local graphics3d = require('haylen.graphics3d')

local behindMenu = graphics3d.newBlur({radius = 0})
graphics3d.addPostEffect('behindMenu', behindMenu, {owner = self})
camera.post = {effects = {'behindMenu'}}

local function openMenu()
    behindMenu.radius = 12
end
```

In C++, each effect is a class of its own with the same options, such as `graphics3d::EdgeLines3D`, and a camera takes them as settings:

```cpp
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/EdgeLines3D.hpp"

using namespace haylen;

graphics3d::Camera3D camera;
camera.post.effects = {{.name = "edgeLines", .settings = graphics3d::PostSettings3D::of(graphics3d::EdgeLines3D::Options{.width = 2.0F})}};
```

A plugin makes an effect of its own the same way: its class derives from `graphics3d::ShaderEffect3D`, names its shader package and turns its options into the values of the shader.

### Post materials

A post material is a shader of the app that a view runs on its image at a stage of its post chain, such as a vignette of its own, scanlines, a dither or the palette of an old screen. Its stage, `'display'` by default, says what the image holds. At the stage of the display, the image holds the linear colors of the display after the tone mapping and the grading, from 0 to 1. At the stage of the output, it holds the colors encoded for the destination, such as with the curve of sRGB, so a palette compares the colors that people see. A material may also run at the stage of the scene, on light before the antialiasing, or of the lens, on light after it, as the built-in effects do. A material that adds much light at these two stages stops it at the constant `kHaylenBrightestLight` of the [shader library](../graphics/shaders.md#the-shader-library), as they do, so no pixel passes what the image holds. The view runs the effects of each stage in the order that its camera names them, so a camera with scanlines and a palette always draws the palette after the scanlines when the palette runs at the stage of the output.

The views of the display and the output draw on an image of half floats of the size of the area of the view, and the view copies the result into its destination, so a material sees whole pixels of the screen at any resolution scale. A device whose views keep their light [in 8 bits](rendering.md#color-formats) keeps these colors in 8 bits of sRGB too. A view of a stereo display or a turned display gets the same copy that a view without post materials gets.

A source includes `haylen/3d/post3d.glsl`, pastes `haylen_post3d_fragment` into its fragment stage, defines `vec4 haylen_post(HaylenPost p)`, which returns the color of a pixel, pastes `haylen_post3d_main` after it and declares its one program with the vertex stage `haylen_post3d_vs`. Its own uniform blocks start at binding 2 and its own textures at binding 5, since bindings 1 to 4 hold the images of the view, as the [shader library](../graphics/shaders.md#the-shader-library) lists. The tooling [compiles it](../graphics/shaders.md#compiling) like any other shader of the app. The library gives the program its variant `stereo`, which draws both eyes of an [XR session](../xr/rendering.md) at once in a pass of two views over images of two layers, and `HaylenPost` hands each pixel the numbers of its own eye, so the same `haylen_post` serves one eye and two.

```glsl
@include haylen/3d/post3d.glsl

@fs scanlines_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform scanlines_params {
    float strength;
};

vec4 haylen_post(HaylenPost p) {
    float row = mod(floor(p.pixel.y), 2.0);
    return vec4(p.color.rgb * (1.0 - strength * row), p.color.a);
}

@include_block haylen_post3d_main
@end

@program scanlines haylen_post3d_vs scanlines_fs
```

The app makes the material with [`graphics3d.newPostMaterial`](../lua-api/graphics3d.md#graphics3dnewpostmaterialshader-options), offers it to cameras with `graphics3d.addPostEffect` and sets its uniforms and textures by name, through `set` or as fields of the material, which tweens animate. A camera gives it values of its own in its `post` under the name of the material, which start from the values of the material, so each camera tunes one material.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/scanlines.shader'), {stage = 'display', strength = 0.2})
graphics3d.addPostEffect('scanlines', scanlines, {owner = self})
camera.post = {effects = {'scanlines'}, scanlines = {strength = 0.3}}
```

A uniform block named `scene_<collection>` or `view_<collection>` reads the [parameters that materials share](surfaces.md#parameters-that-materials-share) instead of values of the material, such as the rain of the scene that wets the lens and the grass alike.

In C++, a `graphics3d::PostMaterial3D` takes the shader, the stage and the passes in its options, and `Renderer3D::addPostEffect` offers it to the views under a name, with an owner that ends it.

### The G-buffer in post materials

A post material reads the surfaces of the view, such as for an outline, a fog that thickens with the distance or a rim of light on the edges that face away. After `haylen_post3d_fragment`, its fragment stage pastes the blocks of what it reads: `haylen_post3d_depth` for the depth, `haylen_post3d_normals` for the normals and the roughness, and `haylen_post3d_motion` for how far each pixel moved since the frame before. The view draws its G-buffer for every material that declares one of them, with the depth that its other effects share, so a material asks for nothing in code. Every function takes a place from 0 to 1 on the image, such as `p.uv`, so a material reads the same pixel of the G-buffer whatever the size of its pass or of the area of the view.

| Block | Function | Returns |
| --- | --- | --- |
| `haylen_post3d_depth` | `haylen_post_surface(place)` | Whether a surface drew there, where the sky shows otherwise. |
| `haylen_post3d_depth` | `haylen_post_distance(place)` | The distance in meters along the camera to the surface. |
| `haylen_post3d_depth` | `haylen_post_position(place)` | The point of the surface in the space of the camera. |
| `haylen_post3d_depth` | `haylen_post_read_depth(place)` | The value of the depth image. |
| `haylen_post3d_motion` | `haylen_post_read_motion(place)` | How far the surface moved on the image since the frame before, as a share of the image. |
| `haylen_post3d_normals` | `haylen_post_identity(place)` | A number that tells the mesh instance from those around it, and 1 for a raw shader, which writes none. |
| `haylen_post3d_normals` | `haylen_post_normal(place)` | The normal of the surface in the world. |
| `haylen_post3d_normals` | `haylen_post_roughness(place)` | The roughness of the surface. |

This fog of the display mixes a color into the surfaces by their distance:

```glsl
@include haylen/3d/post3d.glsl

@fs fog_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth

layout(binding=2) uniform fog_params {
    vec4 color;
    float density;
};

vec4 haylen_post(HaylenPost p) {
    float distance = haylen_post_surface(p.uv) ? haylen_post_distance(p.uv) : 1000.0;
    float amount = 1.0 - exp(-density * distance);
    return vec4(mix(p.color.rgb, color.rgb * p.color.a, amount), p.color.a);
}

@include_block haylen_post3d_main
@end

@program fog haylen_post3d_vs fog_fs
```

A device that samples no depth image of 3D views runs no material that reads the G-buffer, and one that draws no image of motion runs no material that reads the motion, which `material:support()` tells with the reason.

### Passes of post materials

A post material may run in several passes, such as a glow that keeps the bright light on an image of a quarter of the size, blurs it there and adds it to the view. The source declares a feature for each kind of pass with `@feature` and the variants of its program with `@variants`, and the code of each pass follows its define. The variants of the library reach only a program that declares none of its own, so a source that declares them names its program in `@variants` and lists `[stereo]` with its own features, and a material without the variant `stereo` of a pass raises an error once a view of two eyes draws it. The `passes` of the material list the features of the variant that each pass draws and the number that divides the size of the view into the size of its image. Each pass reads the image of the pass before it with `haylen_post_read`, the first one the image of the view, and every pass reads the image of the view with `haylen_post_read_light`. The last pass draws the result at the size of the view, so its scale is 1.

```glsl
@include haylen/3d/post3d.glsl

@feature bright GLOW_BRIGHT
@feature blur GLOW_BLUR
@variants glow [bright] [blur] [stereo]

@fs glow_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform glow_params {
    float threshold;
    float strength;
};

vec4 haylen_post(HaylenPost p) {
#if defined(GLOW_BRIGHT)
    return vec4(max(p.color.rgb - vec3(threshold), vec3(0.0)), 0.0);
#elif defined(GLOW_BLUR)
    vec2 step = 1.0 / p.size;
    vec3 sum = vec3(0.0);
    for (int x = -2; x <= 2; x++) {
        for (int y = -2; y <= 2; y++) {
            sum += haylen_post_read(p.uv + vec2(x, y) * step).rgb;
        }
    }
    return vec4(sum / 25.0, 0.0);
#else
    vec4 view = haylen_post_read_light(p.uv);
    return vec4(view.rgb + p.color.rgb * strength, view.a);
#endif
}

@include_block haylen_post3d_main
@end

@program glow haylen_post3d_vs glow_fs
```

```lua
local glow = graphics3d.newPostMaterial(assets.shader('shaders/glow.shader'), {
    stage = 'lens',
    passes = {{features = {'bright'}, scale = 4}, {features = {'blur'}, scale = 4}, {}},
    threshold = 1,
    strength = 0.6,
})
graphics3d.addPostEffect('glow', glow, {owner = self})
camera.post = {effects = {'glow'}}
tween.to(glow, 2, {strength = 1.2}, {owner = self, repeatCount = -1, loopMode = 'pingPong'})
```

The same material in C++ names its passes in its options:

<!-- example
haylen::core::Lifetime getLifetime();
void example(haylen::core::Engine& engine, const haylen::graphics::Shader& shader)
-->
```cpp
#include <array>
#include <memory>
#include <utility>

#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"

using haylen::graphics3d::PostMaterial3D;

PostMaterial3D::Options options{.shader = shader, .stage = PostMaterial3D::Stage::Lens, .passes = {{.features = {"bright"}, .scale = 4}, {.features = {"blur"}, .scale = 4}, {}}};
auto glow = std::make_shared<PostMaterial3D>(engine.getGraphics(), std::move(options));
const std::array<float, 1> strength{0.6F};
glow->set("strength", strength);
engine.getService<haylen::graphics3d::Renderer3D>().addPostEffect("glow", glow, getLifetime());
```

### Masks of effects

An effect may change only some pixels of a view, such as a glow on the lamps alone or a palette on everything but the player. The camera gives it a `mask` next to its settings in its `post`: the `layers` and the `stencil` of the instances it covers, or every other pixel with `invert`. Each instance carries a `stencil` from 0 to 255 next to its `layers`, so a mask picks instances by both without moving them to other layers, which the cameras read to see them. A pixel belongs to a mask when its nearest opaque or masked surface is an instance of the mask, so a wall in front of a lamp keeps the glow off.

The view draws each different mask of its effects once in a frame, after its G-buffer: it draws the instances of the mask through the pass of outlines of the surface contract, at the samples of the view, and compares them with the depth of the G-buffer to keep only those in sight, so the edges of the mask keep the antialiasing of the view and a surface shader that moves its vertices or discards pixels shapes the mask as it shapes the surface. A mask for an effect of the scene follows the jitter of the frame, as the light of the scene does, so the antialiasing gathers its edges. After a masked effect, the view mixes the result of the effect with what the effect read by the mask, in an image of its own, so an effect needs to know nothing of masks, and the effects of plugins take one the same way. Since a mask draws through the pass of outlines and reads the G-buffer, an app that lists `graphics3d.features` lists `outlines` and `screenEffects` for its masks, and a device that samples no depth image runs no masked effect and says so in the log once.

```lua
local lamp = world:add({mesh = lampMesh, materials = {glass}, layers = 2, stencil = 1})
graphics3d.addPostEffect('glow', graphics3d.newBloom({intensity = 0.4}), {owner = self})
-- The app added its post material under the name `palette` before.
camera.post = {effects = {'glow', 'palette'}, glow = {mask = {layers = 2, stencil = 1}}, palette = {mask = {layers = 4, invert = true}}}
```

### Less motion

While the person asks the system for less motion, which [`accessibility.settings().reducedMotion`](../lua-api/accessibility.md#what-follows-the-settings) reads, the motion blur, the radial blur and the afterimage leave the light as it is, and the grain of the lens, the faults of the glitch and the pulse of an [outline](rendering.md#outlines) hold still, so a view never blurs or flickers for someone who gets sick from motion. The depth of field, the bloom and the other effects of the lens keep their look, since they hold still on a still image. The `'flashReduction'` that a camera names in its `effects` then keeps the light of the view from flashing, as the [accessibility guide](accessibility.md#flashes) explains.

### Effects of the lens of plugins

An app or a plugin adds an effect of its own with [`graphics3d.addPostEffect`](../lua-api/graphics3d.md#graphics3daddposteffectname-effect-options), or in C++ with `Renderer3D::addPostEffect` and a class that implements `PostEffect3D`, the interface that every built-in effect of the lens implements. An effect that answers `false` in `changesView` for its settings, such as a strength of 0, costs a view on the screen nothing. An effect tells with `getStage` whether it runs as an effect of the scene, before the antialiasing, of the lens, of the display or of the output, where it reads the colors of the display or the encoded colors of the destination on an image of the size of the area of the view, as the [post materials](#post-materials) do, and the matrices of the view that it reads place points on its light with the jitter of the frame before the antialiasing and without it after. An effect asks the view for the depth, the normals or the motion of its G-buffer, and reads the light of the view, the camera with every setting of the view, the name it took, the settings that the camera gives it, empty when it gives none, the lights of the world, and in `skyIlluminance` the light that the environment of the view sheds on a floor. An effect that fills the view with the light around the camera, such as that of the water it stands in, asks for `probeLight` in its needs and reads the light of the [grids of light probes](light-probes.md) there from the one pixel of `probeLight`, with the share that they leave to the light of the environment in its alpha. The texture is empty in a view without grids. It writes its result into the output image that the view hands it, or an image of its own, and returns the image that holds it. In a view that clears only its depth and keeps the light that adds to what lies behind it, as [views over 2D](rendering.md#views-and-2d-canvases) describe, the frame also hands the effect that light in `additive`, with `additiveOutput` for its result, at every stage, as the colors of the display or the encoded colors of the added light at the stages of the display and the output. An effect that moves or blurs the light does the same to it, an effect that adds light adds the same light to it and asks for `added` in its needs, so a view without blended surfaces keeps that light for it, and the effect returns the image of that light next to its light, as the antialiasing methods of apps and the post materials do. Its settings are a `PostSettings3D`, a value of the options type of the effect that `PostSettings3D::of` makes, such as `Bloom3D::Options` for a bloom, so a plugin declares a type of its own as the built-in effects do: the effect checks a value with `checkSettings`, which refuses settings of another type or values its options refuse, and draws with `frame.settings` where they are not empty. A plugin lets Lua give its effect settings with `lua::PostEffects3D::add<Effect, Options, read, push>(L)` in the install of its Lua module, the functions that turn its options from and into a Lua table, which every built-in effect adds the same way, and `graphics3d.addPostEffect` then takes the Lua objects of its class. An effect whose settings depend on the effect itself, such as a post material, whose settings are values of its shader, adds a reader that takes the effect too, `read(L, index, effect)`, through the same `add`. The frame also tells whether the person asked for less motion, which an effect that blurs or animates the image follows, and an effect that changes in every frame, such as grain, answers that it is settling, so an app that redraws on change keeps drawing.

## Effects of the screen

An effect of the screen is a step that a view runs on what it sees before its surfaces light themselves, such as ambient occlusion, contact shadows, reflections or the light that surfaces bounce onto each other. A camera names its effects in `effects`, in the order they run. A view whose camera names effects first draws its opaque and masked surfaces once more, one sample each, into a thin G-buffer: a depth image and an image of their normals, folded onto an octahedron in two channels, with their roughness. Blended surfaces stay out of it. A view whose camera names no effect draws no G-buffer and costs nothing more.

Each effect reads the G-buffer and writes the light of the screen of the view, which every lit surface of the G-buffer then reads at its pixel:

- The occlusion image keeps in its red channel the share of the light of the sky, the ambient and hemisphere lights, that reaches each pixel, and in its green, blue and alpha channels the share of the direct light of each of the first three lights of the view that ask for `contactShadows`. The first effect that writes the image in a frame starts all of its channels at full light, and the effects after it keep what they find. An effect of C++ opens the image for that with `openOcclusion` of `ViewEffect3D::Surfaces`.
- The image of reflections keeps the light that the surfaces mirror, which replaces their reflection of the sky by the share that the effect found.
- The image of indirect light keeps the light that other surfaces bounce onto each pixel, which the surfaces add to their diffuse light, taking the light of the sky only for the share that found nothing.

The screen comes first. Where another effect of the camera writes reflections or indirect light too, the `screenReflections` and the `screenGlobalIllumination` draw what they found over it and leave it the rest. The `voxelGlobalIllumination` fills only the share that the effects of the screen left. These three give the same image in every order that the camera names them, while an [effect material](#effects-of-an-app) replaces what the effects before it wrote.

The lit surfaces of a view whose effects write the light of its screen read all three images at their pixel, through programs of their own, while a view without such effects keeps the programs that read none. An image that no effect of the view writes is an image of one black texel in its place, so a view with ambient occlusion alone pays two more reads of one texel that stays in the cache for each lit pixel, and no image of the size of the view. Blended and transmissive surfaces stay out of the G-buffer, so the images tell of the surface behind them, and they take the light of the sky and of the lights without the occlusion, the contact shadows and the reflections of the screen.

### History and motion

Effects that measure each pixel with a few samples spread their samples differently in every frame and gather them over the frames. For them the G-buffer also keeps the motion of each pixel since the frame before, from the matrices of the camera and of each instance in both frames, from the skin, the morph targets and the [motion of the vertices](meshes.md#motion-of-the-vertices) of its mesh and from the turn of the sky, and the view keeps the depth image of the frame before and the light it drew then. The light of the frame before is what reflections and indirect light take where their rays meet a surface, since this frame has not lit its surfaces yet.

The denoiser `Denoiser3D`, which the effects of the engine and of plugins share, takes the noise out of what an effect measured. Its temporal step blends each pixel with its history, which follows the motion to where the surface lay in the frame before. The history holds only where the depth of the frame before shows the same surface there, and it is clipped to the spread of the values around the pixel, so a surface that moves leaves no trail and a surface that changes takes its new values at once. Its spatial step blurs the result over steps of 1, 2, 4 and 8 pixels across surfaces of one depth and one facing only. A history that starts, in the first frame of a view, after a cut and in each tile of a capture, gathers the plain average of its frames until that average weighs as much as the share of the history, so its first frame leaves nothing that must fade. The noise of every effect of the engine turns over a cycle of `ViewEffect3D::kNoiseFrames` frames, 64. While a view holds still, with the same camera, instances, surfaces and lights, the history gathers the plain average of its frames without a test of the depth or a clip, since nothing but the noise changed, and once it gathered the 64 frames of the cycle, which hold every pattern of the noise once, the denoiser keeps that result while the view holds still, so the effect may skip measuring its frames with `Denoiser3D::keeps`. A still view therefore converges into an image that stays, and the renderer keeps an app that redraws on change drawing until then. An effect whose settings change calls `Denoiser3D::restart`, so the history gathers the frames of the new settings alone.

### Tiers

The 3D renderer runs on the modern tier on devices whose vertex and fragment stages read [storage buffers](../graphics/rhi.md#storage-buffers), as Metal, Direct3D, Vulkan, OpenGL 4.3, WebGPU and OpenGL ES 3.1 on a driver that gives both stages at least 4 do, and on the portable tier on WebGL2, OpenGL ES 3.0 and the other drivers of OpenGL ES 3.1. `graphics3d.tier()` tells which. An effect may run another way on the portable tier or on a device that lacks a format it needs, which it reports with `support()` as `fallback` with a reason, or not run at all, as `unsupported`. The log says once for each effect when it does not run as itself, and a view leaves an effect that cannot run out without an error, so a camera names the same effects on every device.

| Effect | Modern tier | Portable tier |
| --- | --- | --- |
| `ambientOcclusion` | Horizons, with their history. | Points of the hemisphere. |
| `contactShadows` | Rays with their history. | Rays with their history, and rays whose steps keep their places where the device draws no half floats. |
| `screenReflections` | Rays with their history. | Rays with their history, and `unsupported` where the device draws no half floats. |
| `screenGlobalIllumination` | Rays with their history. | `fallback`: the surfaces take the light of the sky alone. |
| `voxelGlobalIllumination` | Rays with their history, and `unsupported` where a compute program reads fewer than eight storage buffers or the device writes no images of half floats from it. | `unsupported`: the surfaces keep the light of the sky, the probes and the light maps. |

### Ambient occlusion

Ambient occlusion darkens the light of the sky in creases, corners and the gaps between objects, where the surfaces around a point hide much of the sky above it. It measures at half the size of the view, from the depth and the normals at that size, counting only surfaces within the `radius` in meters, so a wall far behind an object never darkens it. A sample that lands outside the view hides nothing, so the edges of the view darken no more than its middle. The pixels of each square of 4 by 4 take their samples along 16 different turns, and a blur over such a square gathers all of them, so a surface shows no noise already in the first frame it is in sight. The result then comes up to the size of the view. Both steps weigh each pixel by how near its depth lies to the depth of the surface, so the darkening of one surface never bleeds onto the surface behind it. The `intensity` scales the darkening.

The `method` picks how it measures. `horizons` searches along two slices of the hemisphere of each pixel for the highest surface on each side within the radius, and gives the share of the sky between the horizons, weighted by the cosine, that the surface sees. Each step along a slice finds the surface where the ray of its exact place meets the plane of the surface under it, so its point lies in the plane of the slice and a flat surface raises no horizon above itself and keeps all of its light. The slices turn every frame, and the history gathers them. `hemisphere` places 12 points through the hemisphere above each surface, turned by an angle of its own for each pixel, and looks at the surface that the view sees where each one lands. That surface hides the sky below it as a horizon does, and the `bias`, the share of the radius by which it must stand above the plane of the surface, keeps flat surfaces from darkening themselves. With both methods a surface hides less over the outer part of the radius, about three fifths of it, and nothing past it, so what floats farther away leaves no dark rim. The `horizons` count this fade for each part of a surface by itself: along a slice, from the nearest surface to the farthest, each one raises the horizon by what it stands above those before it times its own fade. So a wall that starts near a point and rises out of the radius hides the sum of what its parts hide, as traced rays that lose their weight with their length find it. They darken creases about as much: around a box of one meter on a floor, seen from 20 to 60 degrees above the floor with a radius of half a meter, the shares of the sky that they hide differ by at most 0.26. They differ most under a thing that floats low within the radius, such as a plate half a meter wide an eighth of a meter over the floor, where `hemisphere` hides up to 0.34 less. Without a method, the effect measures by the horizons on the modern tier and by the hemisphere on the portable tier.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), effects = {'ambientOcclusion'}})
local wide = graphics3d.newAmbientOcclusion({radius = 2, intensity = 0.8})
graphics3d.addEffect('wideOcclusion', wide)
local overview = graphics3d.newCamera({position = m.vec3(0, 30, 30), effects = {'wideOcclusion'}})
```

### Contact shadows

Contact shadows are the short shadows where a surface meets another, such as the feet of a character on the ground, which the texels of a shadow map are too coarse for. From each pixel, the effect marches a short ray of `length` meters toward each light of the view that asks for `contactShadows`, at most three, through the depth that the view sees. A surface that the view sees in front of a step, within `thickness` meters behind it, holds back the light of that light at the pixel, fading toward the end of the ray. The lights may cast shadow maps too, and the contact shadows add the shadows that the maps miss.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -1, -0.5), castsShadows = true, contactShadows = true})
camera.effects = {'ambientOcclusion', 'contactShadows'}
```

### Reflections of the screen

The reflections of the screen show what the view sees in the surfaces that mirror it, such as a polished floor. At half the size of the view, the effect marches a ray from each surface smoother than `maxRoughness` along its reflection, spread by its roughness, through the depth that the view sees, up to `distance` meters, in 32 steps of one size on the screen that stop at the edge of the view, so a far object and a near one take as many steps. Its denoiser narrows its blur with the roughness of each surface, so a mirror keeps a sharp reflection and a rough floor a soft one. Where the ray meets a surface that faces it, it takes the light that the view drew there in the frame before. The reflection fades near the edges of the view, toward the end of the ray and toward the most rough, and where a ray finds nothing, the surface keeps reflecting the [reflection probes](reflection-probes.md) around it and the sky of its ambient and hemisphere lights, so the reflections never end at a hard line.

### Global illumination of the screen

The global illumination of the screen is the light that the surfaces a view sees bounce onto one another, such as the red of a wall on the floor beside it. At half the size of the view, the effect marches a ray from each surface into a direction spread over its hemisphere by the cosine, up to `distance` meters, and takes the light of the frame before where the ray meets a surface that faces it. The surfaces add what the rays found to their diffuse light and keep the light of the sky for the share of the rays that found nothing. It runs on the modern tier, and on the portable tier the surfaces take the light of the sky alone.

```lua
camera.effects = {'ambientOcclusion', 'screenReflections', 'screenGlobalIllumination'}
local mirror = graphics3d.newScreenReflections({distance = 30, maxRoughness = 0.4})
graphics3d.addEffect('longReflections', mirror)
print(graphics3d.tier(), graphics3d.newScreenGlobalIllumination():support().state)
```

### Global illumination of the voxels

The effects of the screen find only the light of what the view sees. The global illumination of the voxels also finds the light of what lies behind the camera, around a corner or outside the view. A voxel is a small cube of space. The renderer keeps a volume of voxels around the camera, and each voxel near a surface holds the light that this surface sends out: what it glows, and what it throws back from the lamps, the sky and the other surfaces. The effect sends rays from each pixel through this volume, three over the hemisphere for the indirect light and one for the reflection. Each ray stops at the first surface that it meets and takes the light of that surface, so a wall holds back the light behind it.

The effect is off until a camera names it. A panel that glows then lights the next room through the open door, and its light leaves when the panel leaves:

```lua
local graphics3d = require('haylen.graphics3d')

camera.effects = {'ambientOcclusion', 'voxelGlobalIllumination'}

local detailed = graphics3d.newVoxelGlobalIllumination({voxelSize = 0.125, distance = 30})
graphics3d.addEffect('detailedIllumination', detailed, {owner = self})
print(detailed:support().state)
```

The volume has four levels around the camera. The voxels of the first level are `voxelSize` meters wide, 0.25 by default, and those of each next level are twice as wide. Two values of the [quality](rendering.md#quality) set its price:

- `voxels.resolution` is the count of voxels along the width of each level, whose height has half as many. With 96 voxels of 0.25 meters, the first level is 24 meters wide and 12 meters high, and the last one 192 and 96 meters. The volume takes about 11 MiB of memory with 64 voxels, 35 MiB with 96 and 84 MiB with 128. Views of one world whose cameras stand close together share one volume.
- `voxels.blocksPerFrame` is the most blocks of 8 by 8 by 8 voxels whose surfaces change in one frame. Only the blocks around something that moved change, and those that enter while the camera moves. Four times as many blocks take their light anew in a frame.

These rules hold for the volume:

- **It counts the light once.** The rays give a surface its indirect light with a share, how much of the hemisphere they found covered. This light replaces the light of the sky, the [light probes](light-probes.md) and the light maps for that share, and the surface keeps theirs for the rest. A surface that has both a live grid and the volume therefore takes the volume where its rays met surfaces and the grid elsewhere.
- **It never grows without an end.** A surface throws back at most nine tenths of the light that falls on it, so a closed white room settles at no more than ten times the light of its lamps.
- **A lamp that goes out leaves it.** The blocks with surfaces take their light one after another, and a round takes as many frames as those blocks divided by four times `voxels.blocksPerFrame`, rounded up. The direct light of the lamp leaves in the first round and its bounces fade over the next ones, and the volume rests after 32 rounds. A room of 100 such blocks at the default of 32 rests after 32 frames, and a street of 1500 after 384. The history of the effect fades over its own frames on top of that.
- **A still world costs no more light.** Once the volume rests and the view holds still, no block changes and the effect keeps its result.
- **The first frame is whole.** The volume takes four times the blocks until the app shows its first complete frame, and the splash screen waits until every block has its surfaces and four rounds of light.

The volume has its middle at the camera, which fits a player who walks through the world. A camera that looks at its subject from far away, such as one that orbits a house or flies over a city, would see it in the large voxels of a wide level. The option `centerDistance` moves the middle that many meters in front of the camera, so the small voxels lie around the subject:

```lua
local house = graphics3d.newVoxelGlobalIllumination({voxelSize = 0.1, centerDistance = 14})
graphics3d.addEffect('houseIllumination', house, {owner = self})
```

A mirror shows the voxels as blocks. The reflections of the volume therefore fade below the roughness of `roughnessFade`, 0.2 by default, down to nothing on a perfect mirror, which keeps the [reflection probes](reflection-probes.md) and the sky. Set `roughnessFade` to 0 to keep the reflections of the volume on every surface, such as in a room without a reflection probe, whose smooth floor would otherwise mirror the sky through its walls. A surface takes its reflections in this order: the screen, the volume, the reflection probes and the sky.

Know these limits before you use it:

- **A little light shows behind a wall that is much thinner than a voxel.** The rays stop at such a wall, but a voxel that both of its sides share holds the light of one side alone, so a faint part of a bright room may show in a dark room next to it. Build the wall about as thick as `voxelSize`, or make `voxelSize` smaller, which makes every level smaller too. The levels farther away have larger voxels, so the same wall may show it at a distance. A [live grid of light probes](light-probes.md#grids-that-follow-their-world) in the room does not leak through thin walls.
- Skinned characters, meshes with morph targets, particles, sprites, texts and the materials that [no path sees](path-tracing.md#what-the-usual-drawing-keeps) take the light and throw none back.
- The volume holds the instances of every layer, also those that the camera leaves out. Each light still reaches only the instances that share a [layer](lighting.md#lights-of-some-layers) with it.

A live grid with several levels reads the same volume, as the [guide of the light probes](light-probes.md#a-grid-around-the-player) explains.

### Effects of an app

An app writes an effect of its own as an effect material, a shader that measures the light of the screen on the surfaces of a view, such as an ambient occlusion, reflections or indirect light. It is written like a [post material](#post-materials), with the same blocks for the depth, the normals and the motion of the view, and includes `haylen/3d/effect3d.glsl` instead. The surfaces have no light yet when an effect runs, so its first pass reads white from `p.color`. The library adds these functions:

| Block | Function | What it gives |
| --- | --- | --- |
| `haylen_effect3d_frame` | `haylen_effect_turn(direction)` | A direction of the world, such as the one that `haylen_post_normal` reads, in the space of the camera, where `haylen_post_position` gives its points. |
| `haylen_effect3d_frame` | `haylen_effect_noise(p, shift)` | A number from 0 to 1 for the pixel, spread evenly among the pixels around it. Each `shift` gives another number for the same pixel. |
| `haylen_effect3d_frame` | `haylen_effect_project(point)` | The place from 0 to 1 on the image where a point of the space of the camera lands, with 1 in `z` where the image shows it. |
| `haylen_effect3d_light` | `haylen_effect_read_light(point)` | The light that the view showed in the frame before at a point of the space of the camera, with 1 in its alpha, or 0 where that frame did not show it. |

The block of the light holds the functions of the frame too, so a stage pastes one of the two. The uniform blocks of the source start at binding 3 and its textures at binding 6. The option `output` names the image that the material writes, and so what `haylen_post` returns:

| Output | What the shader returns |
| --- | --- |
| `occlusion` | The share of the light of the sky that reaches the pixel in the red channel, from 0 to 1. |
| `reflections` | The light that the surface mirrors, without exposure, premultiplied by the share in its alpha that it replaces of the reflection of the sky. |
| `indirect` | The light that other surfaces bounce onto the pixel, premultiplied the same way by the share that it replaces of the light of the sky. |

A material that measures each pixel with a few samples is noisy. The option `denoise` gives it a [denoiser](#history-and-motion) of its own, which gathers the samples over the frames, for which the noise of the library changes in every frame. With a denoiser, the last pass may also draw at a `scale`, such as 2 for half the size of the view, and the result reaches the size of the view without crossing the edges of surfaces. This occlusion spreads 8 points over the hemisphere of each pixel at half the size and counts those that lie behind what the view sees:

```glsl
@include haylen/3d/effect3d.glsl

@fs corners_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth
@include_block haylen_post3d_normals
@include_block haylen_effect3d_frame

layout(binding=3) uniform corners_params {
    float radius;
};

vec4 haylen_post(HaylenPost p) {
    if (!haylen_post_surface(p.uv)) {
        return vec4(1.0);
    }

    vec3 origin = haylen_post_position(p.uv);
    vec3 normal = haylen_effect_turn(haylen_post_normal(p.uv));
    float hidden = 0.0;
    for (int index = 0; index < 8; ++index) {
        float angle = 6.2831853 * fract(haylen_effect_noise(p, 0.0) + float(index) * 0.618);
        float height = 1.0 - 2.0 * fract(haylen_effect_noise(p, 31.0) + float(index) / 8.0);
        float across = sqrt(max(1.0 - height * height, 0.0));
        vec3 direction = normalize(normal + 0.99 * vec3(cos(angle) * across, sin(angle) * across, height));
        vec3 point = origin + direction * radius * fract(haylen_effect_noise(p, 57.0) + float(index) * 0.755);
        vec3 landing = haylen_effect_project(point);
        if (landing.z > 0.5 && haylen_post_surface(landing.xy)) {
            float behind = -point.z - haylen_post_distance(landing.xy);
            hidden += behind > 0.03 * radius && behind < radius ? 1.0 : 0.0;
        }
    }
    return vec4(vec3(1.0 - hidden / 8.0), 1.0);
}
@include_block haylen_post3d_main
@end

@program corners haylen_post3d_vs corners_fs
```

```lua
local corners = graphics3d.newEffectMaterial(assets.shader('shaders/corners.shader'), {
    output = 'occlusion',
    passes = {{scale = 2}},
    denoise = {history = 0.9, spatialPasses = 2},
    radius = 0.5,
})
graphics3d.addEffect('corners', corners, {owner = self})
camera.effects = {'corners'}
```

A material with a denoiser stops measuring once a still view gathered every pattern of the noise, and a change of one of its values starts that gathering over, while the history goes on toward the new values. A value that changes in every frame, such as a time, therefore keeps its noise low too. A material without a denoiser draws every frame as it is, its noise stays in place, and its last pass has the size of the view. The occlusion keeps the contact shadows of the other channels, so both effects work together, while two effects that write the same image of a view leave the one that the camera names last. In C++ the class is `EffectMaterial3D`.

### Effects of plugins

The renderer offers the effects by name. It offers the built-in ones as `ambientOcclusion`, `contactShadows`, `screenReflections`, `screenGlobalIllumination` and `voxelGlobalIllumination`, and an app or a plugin adds more with `addEffect`, the same way, so an effect of a plugin reads the same G-buffer and writes the same images as the built-in ones. An effect added with an owner leaves with it, and a camera that names an effect that nobody added raises `No effect of 3D views has the name "<name>". Add the effect with "addEffect" before a camera names it.` A camera with an `obliquePlane` cannot take effects, since the oblique plane bends the depth that the effects read distances from. A device that samples no depth image of the format of the views runs none of these effects, so its views draw without them, and the log says why once for each effect.

A plugin writes an effect in C++ as a `graphics3d::ViewEffect3D`. It tells how it runs on the tier and the capabilities of the device, what it reads of a view, the motion, the light of the frame before and the volume of voxels around the camera, and the images it writes. Its `render` receives the G-buffer, the matrices of the view in this frame and the one before, the numbers that place its pixels, the images of the light of the screen and the lights with contact shadows, draws its passes through the frame composer and returns `true` while its images still change in a view that holds still. While it answers `false` in `changesView`, a view on the screen leaves it out with the G-buffer that it would ask for. The `written` of the view names the images that the effects before it wrote in this frame. The light there is premultiplied by its share in the alpha, so an effect that keeps the image and blends goes over it or fills the share that is left. An effect that answers a `voxelSize` above 0 in its needs reads the [volume of voxels](#global-illumination-of-the-voxels) in `voxels`, which is null while the volume holds no light yet. Its program pastes the block `haylen_voxels3d` of `haylen/3d/voxels3d.glsl` after the block `haylen_view3d` of `haylen/3d/view3d.glsl`. Its function `haylen_voxel_trace` finds the first surface along a ray with the light that it sends out, `Voxels::bind` puts the images into the slots of the block, and the numbers of `Voxels::block` go into the slot `Voxels::kBlockSlot`. The `voxelCenterDistance` of its needs moves the volume in front of the camera. Effects that ask for different sizes share the volume of the smallest one. Its `getTileChanges` lists, as sentences, what it draws differently in the tiles of a [large capture](rendering.md#captures). Its programs read the G-buffer with the functions of `haylen/3d/view3d.glsl` of the [shader library](../graphics/shaders.md), which unfold the normals and turn a pixel and its depth into a point in the space of the camera on every graphics API, with reversed or logarithmic depth, and a `Denoiser3D` of its own gathers its samples, whose `upsample` brings an image smaller than the view to its size.

<!-- example
extern haylen::core::Connection connection;
struct HazePlugin {
    void start(haylen::core::Engine& engine);
};
-->
```cpp
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Engine.hpp"

class Haze final : public haylen::graphics3d::ViewEffect3D {
  public:
    explicit Haze(haylen::graphics::Device& device) : denoiser(device, kLightFormat, {}) {}

    Support getSupport(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {};
    }
    Needs getNeeds(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.motion = true};
    }
    Outputs getOutputs(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.indirect = true};
    }
    bool render(const Surfaces& surfaces) override {
        // Draw passes that read surfaces.depth and surfaces.normals through surfaces.composer with noise that turns by surfaces.frame % kNoiseFrames, denoise them and write surfaces.indirect with denoiser.upsample, and skip the passes while denoiser.keeps(surfaces).
        return denoiser.isSettling(surfaces);
    }
    std::vector<std::string> getTileChanges(int) const override {
        return {};
    }

  private:
    haylen::graphics3d::Denoiser3D denoiser;
};

void HazePlugin::start(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    connection = renderer.addEffect("haze", std::make_shared<Haze>(engine.getGraphics()));
}
```

### Effects of plugins of any language

A plugin of any language adds an effect through the service `haylen.graphics3d.ViewEffects3D` of the plugin contract, under a name and an owner. Its object follows the interface `haylen.graphics3d.ViewEffect3D`, which has the functions of the C++ class: `getSupport`, `getNeeds` and `getOutputs` say how the effect runs on the tier, what it reads and which images it writes, `render` draws it, and `listTileChanges` says what it draws differently in the tiles of a capture. Only `getOutputs` and `render` are required, and an effect without `getSupport` runs in full on every device. A camera names the effect in its `effects` like a built-in one.

The frame that `render` receives names every image by its id. The effect draws on the [device of the app](../graphics/rhi.md#the-device-of-the-app), which takes those ids as the images of its passes and its draws. A program of the effect reads the depth and the normals with the numbers of each eye, and a pass covers both eyes of a view of two eyes with `views` set to the count of the eyes. This effect lets a part of the light of the sky reach the surfaces of a view:

```cpp
#include <array>
#include <cstdint>

#include "haylen/3d/graphics/ViewEffect3DProvider.hpp"
#include "haylen/3d/graphics/ViewEffects3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/DeviceClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

using Effect = haylen::graphics3d::ViewEffect3DClient;
using Graphics = haylen::gpu::GraphicsDeviceClient;

class Dusk final : public haylen::graphics3d::ViewEffect3DProvider {
  public:
    explicit Dusk(Graphics value) : device(value) {}

    Effect::Outputs getOutputs(Effect::Tier) override {
        // The red channel, which holds the share of the light of the sky.
        return {.occlusion = 1};
    }
    bool render(const Effect::Frame& frame) override {
        const std::array<HaylenGpuGraphicsDeviceColorAttachment, 1> colors{Graphics::ColorAttachment::toC({.image = frame.occlusion, .clear = {0.25F, 1.0F, 1.0F, 1.0F}})};
        device.beginPass({.colors = colors, .label = "dusk", .views = static_cast<std::int32_t>(frame.eyes.size())});
        device.endPass();
        return false;
    }

  private:
    Graphics device;
};

HaylenHandle addDusk(haylen::core::Engine& engine, Dusk& dusk, HaylenOwner owner) {
    return engine.getClient<haylen::graphics3d::ViewEffects3DClient>().add("dusk", dusk.getClient(), owner);
}
```

The plugin makes the object with `Dusk(engine.getClient<haylen::gpu::DeviceClient>().getGraphicsDevice())` and keeps it while the effect is added. An effect that writes images which other effects of the view also write keeps what `written` names, with a pass that loads the image and a pipeline that blends into it or masks the channels of the others. An effect that leaves after a view took it, before the frame ends, is called no more, and the view then lights its surfaces as a view without the effect does.
