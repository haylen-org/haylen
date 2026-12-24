# 🖼️ Rendering of XR

This page covers how the 3D renderer draws a session of XR and keeps it comfortable: the views and images of a frame, the composition layers that a runtime shows over the views, and the comfort options and the play area of the person.

## Drawing a session

A runtime shows the frames of a session in images of its own, such as one image of a headset that holds both eyes side by side, an array with a layer for each eye or the window of an inline session. For each view of the frame, the runtime names the image with its graphics API, its color and depth formats, its size, its layer and the viewport of the view in pixels from the top left, through `getTarget` of the session in the plugin contract. The engine reads them with the views in `haylen.stage.input`, only while the person sees the session, and `session.getTargets()` in C++ returns them.

The function `graphics3d.renderSession(world, session, camera, options)` of Lua, `Renderer3D::renderSession` in C++, draws a world through every view of the frame into its image. The camera places the space of the session in the world: each eye looks from the camera moved and turned by the pose of its view, through the four angles of its field of view, and takes the settings, effects and tone mapping of the camera. The eyes that share an image draw as the subcameras of one group camera, which spans every eye and prepares the world once for all of them, as `renderGroup` does, so the shadows, the culling and the sorting of the world happen once for both eyes. A frame that the person does not see draws nothing. The option `mirror` draws the first eye again into the viewport of the camera in the window, such as a desktop that shows what the person in the headset sees, and the option `order` orders the views among the other views of the frame.

```lua
local graphics3d = require('haylen.graphics3d')

function Scene:render()
    if self.session and self.session.shown then
        graphics3d.renderSession(self.world, self.session, self.camera, {mirror = true})
    else
        graphics3d.render(self.world, self.camera)
    end
end
```

The renderer draws into the images of the runtime through render targets over them, which the [RHI guide](../graphics/rhi.md#images-of-other-owners) describes. It keeps each render target while the runtime hands its image out again, as the images of a swapchain come back every few frames, so a session that draws what it drew before makes no new render target, and it lets go of the render targets of an image that no frame named for a few frames, such as those of a session that ended. The renderer hands the session the near and far planes of the camera through `setDepthRange` of the plugin contract in every frame it draws, so a runtime that turns a late frame to the new pose of the head by the depth of the views, such as the compositor of visionOS or a browser with WebGPU, reads that depth right. The camera of a session takes no stereo, since the runtime gives the eyes, and a frame holds at most four views. The renderer refuses the images of a graphics API other than the one that the app draws through with a sentence that names both.

A headset shows a frame at every period of its frame rate, and when the app misses one it shows the frame before again, turned to the new pose of the head. The method `session:stats()` counts those missed periods, and the app keeps its frames on time by drawing fewer pixels: `session:requestViewScale(scale)` asks the runtime for smaller views, which the `scale` of each view tells once the runtime took it, and `session.foveation`, from 0 to 1, lowers the resolution at the edges of the views, which the lenses of the headset blur anyway. A runtime that keeps the size of its views or has no foveation, such as `inline`, raises its sentence.

The eyes draw through one preparation of the world. The devices of Vulkan, Metal, Direct3D 12, OpenGL, OpenGL ES and WebGL2 draw both eyes in one draw through the [passes of two views](../graphics/rhi.md#passes-of-two-views), into the two layers of an array, and the runtime `openXr` hands such a device both eyes as the two layers of one image. The 3D renderer then draws the world for both eyes in one pass of two views, so every draw runs once for the pair. The steps after the world run on both eyes at once too, in passes of two views over images of two layers: the background of each eye, such as the image of the camera of each eye of augmented reality, with its depth, the logarithmic depth of the camera, whose numbers both eyes share, the G-buffer that the effects of the screen, the soft surfaces, the outlines, the masks of the effects, the debug drawings, the antialiasing and the effects of the lens read, the effects of the screen, such as ambient occlusion and reflections, and the volumes and planar shadows of the lights, whose light and shadows each lit surface reads at the layer of its eye, the soft surfaces, which fade over the depth of the G-buffer at the layer of their eye, the weighted transparency, whose sums and revealage hold a layer for each eye, the transmissive surfaces, which read the copy of the light of both eyes and its mip levels at the layer of their eye, the light that blended surfaces add in a view whose camera clears only its depth, the outlines, whose mask both eyes draw and search at once and each eye draws over its image, the masks that limit the effects of the lens, the lines of debug drawings, which each eye tests against its layer of the depth, the antialiasing, the effects of the lens, the display and the output, the resolution scale and the encoding of the colors. The automatic exposure measures the light of both eyes together, so both eyes take one exposure and never see the scene at two brightnesses, and each eye then tones its layer into the image of the runtime. The eyes draw one after the other in passes of their own only where a pass of two views cannot draw them: on a device without passes of two views, in an app whose `graphics3d.features` leaves out `stereoViews`, when the eyes differ in size or format or take several samples, since a pass of two views draws into images of one sample, and when a [surface shader](../3d/surfaces.md#variants) or a [raw shader](../3d/raw-shaders.md#variants) of the world leaves out the variants of `stereo`. A [post material](../3d/post-processing.md#post-materials) that a camera of a session names draws both eyes through its variants of `stereo`. The count `stereoViews3D` of the rendering statistics of [`debug.stats()`](../lua-api/debug.md) tells how many pairs of eyes drew in one pass.

## Composition layers

A composition layer is an image that the app draws once and that shows over the views of a session on a shape of its own: a `quad`, a flat rectangle facing positive z, a `cylinder`, a section of the inside of a cylinder around its y axis, an `equirect`, a section of the inside of a sphere with an equirectangular image, such as a photo or a video of 360 degrees, and a `cube`, the inside of a cube infinitely far around the viewer with an image on each face, such as a sky. A runtime that composes layers samples the image of a layer once on its way to the lenses, instead of drawing it into the views and sampling it again there, so text, menus and video on a layer stay sharper than the same image on a surface of the world. Layers show over the views in the order the app added them, without the depth of the world.

The method `session:addLayer(options)` of Lua, `Session::addLayer` in C++, adds a layer and answers it. Its options name the kind, the layout, the space, the pose and the size of the shape and the pixels of its image, as [the reference](../lua-api/xr.md#sessionaddlayeroptions) lists. A layer in the space of the session stays in the room, and a layer in the space `viewer` follows the head, such as a panel of subtitles. The layout `sideBySide` gives the left eye the left half of the image and the right eye its right half, and `topAndBottom` gives the left eye the top half and the right eye the bottom half, as 3D videos and stereo panoramas lay their eyes out. The app draws into `layer.target`, a render target, or into each face of a cube through `layer:faceTarget(face)`, in the render hook of every frame that the person sees, since a runtime may hand out another image of its swapchain in each frame. Moving the layer or changing the size of its shape takes effect in the next frame, while its kind, its layout, its space and the size of its image stay. A layer ends when the app removes it, when its owner ends or when the session ends, and a session holds at most 16 layers.

```lua
local graphics = require('haylen.graphics')
local m = require('haylen.math')

function Scene:enter()
    self.menu = self.session:addLayer({kind = 'quad', position = m.vec3(0, 1.4, -1.2), width = 0.8, height = 0.5, pixelWidth = 1024, pixelHeight = 640, owner = self})
end

function Scene:render()
    local target = self.menu.target
    if target then
        graphics.beginCapture(target)
        self.menuGui:draw()
        graphics.endCapture()
    end
end
```

A [panel of GUIs](../3d/world-guis.md#panels-in-a-headset) of the world shows as a layer with one call in each frame, `panel:updateLayer(session, camera)`, which makes, moves and fills a layer of its own.

The runtime `openXr` composes layers, as [OpenXR](openxr.md#layers-anchors-and-foveation) describes, and `webXr` composes them where the browser granted the feature `layers`, as [WebXR](webxr.md) describes. Every other runtime, such as `inline`, and a browser without the feature answer `unsupported` to the layer, and the engine then draws the image of the layer into an image of its own, which `graphics3d.renderSession` lays into the views as an unlit surface of the same shape at the same place, each layer in a view of its own after the world and the layers before it, so the app draws its layers the same way on every runtime and `layer.composed` tells which one it got. The surfaces of a layer infinitely far, a cube and an equirect of a radius of 0, lie around the head halfway to the far plane of the camera, where the eyes see them without parallax. A runtime that composes some kinds and not others draws the layers of the other kinds into the views, under the layers that it composes.

The faces of a cube follow the layout of the cube panoramas of `capturePanorama`, in the order positive x, negative x, positive y, negative y, positive z and negative z, with the rows of each face from the top, as graphics APIs lay out cube textures, so an app fills a sky with six images of a cube or with the faces of a panorama that the renderer captured.

## Comfort and the play area

A rig carries the space of a session through the world of the app, so the person moves through a world larger than the room without walking: `xr.newRig(options)` in Lua and `xr::Rig` in C++. It holds the place of the floor of the space of the session in the world, its turn about the vertical axis and a lift of the height of the eyes. A camera that takes `rig.origin` and `rig.rotation` as its position and rotation draws the session from where the rig stands, and the views, the controllers and the layers follow it, since they all hang from that camera. Every motion of the rig happens around the head of the person, which `session.viewer` reads from the views of the frame, so a turn keeps the head where it is and a teleport puts the feet on the point.

The rig offers the motions that keep a person comfortable, since a world that moves while the body stays still makes many people sick:

- Turning in steps, the default `'snap'`, turns by `snapAngle` each time the stick goes past its threshold, so the person never sees the world turn. A smooth turn, `'smooth'`, turns at `turnSpeed` in proportion to the stick.
- A smooth move goes along the floor where the head looks, at `moveSpeed` for a stick pushed all the way.
- A teleport puts the feet of the person on a point that the app chose and checked, such as the landing of the [arc of a teleport](../3d/navigation.md#teleport-arcs) that the controller aims, which falls onto level ground or a navigation mesh, and turns the head to a yaw when the app names one.
- The vignette darkens the edges of the views while the person turns or moves smoothly, which narrows what the eyes see of the motion. The rig tells its strength in `rig.vignette`, which a camera shows through the vignette of the post effect `lens`, round and over a wide band.
- Recentering puts the person at a point looking along a yaw. A standing person keeps the height that the floor of a session in `localFloor` or `stage` gives, and a seated person, like a session in `local`, which knows no floor, rises to `eyeHeight` through `calibrateHeight`, so a seated person plays a standing game.
- Reduced motion, which the person asks the system for and the rig takes when the app creates it, turns only in steps and darkens the edges at once.

```lua
local m = require('haylen.math')
local input = require('haylen.input')
local xr = require('haylen.xr')

function Scene:enter()
    self.rig = xr.newRig({turning = 'snap', eyeHeight = 1.7})
end

function Scene:update(dt)
    -- The rig moves around the head of the person, which the session knows from its first frame on.
    if not self.session.viewer then
        return
    end

    if not self.placed then
        self.placed = true
        self.rig:recenter(self.session, m.vec3(0, 0, 0), 0, 'standing')
    end

    local dx, dy = input.vector('move')
    self.rig:updateTurn(self.session, input.value('turn'), dt)
    self.rig:move(self.session, m.vec2(dx, -dy), dt)
    self.rig:update(dt)
    self.camera.position, self.camera.rotation = self.rig.origin, self.rig.rotation
    self.camera.post = {effects = {'lens'}, lens = {vignette = self.rig.vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}}
end
```

A session that asks for the space `stage` knows the bounds of the area that the person set up to walk in, where the runtime has them: `session.bounds` lists the points of their polygon on the floor of that space, and `session:boundsDistance(point)` tells how far a point of the space of the session lies inside them, negative outside, so the app shows the walls of the room before the person reaches them. The bus tells `xrBoundsChanged` with the area in square meters when the runtime reports other bounds, such as once the session runs and after the person set the area up again, and `xrBoundsCrossed` once the session knows on which side of the bounds the head stands and whenever the head crosses them.

```lua
local events = require('haylen.events')

events.on('xrBoundsCrossed', function(crossed)
    self.warning.visible = not crossed.inside
end, {owner = self})
```
