# 🌐 WebXR

This page covers the runtime `webXr` of the web: what a browser offers a page, how a session asks for its features, how it draws through WebGL2 or WebGPU and how it reads the sources of input of the browser.

## The runtime webXr

The web platform brings the runtime `webXr`, which runs the immersive modes `immersiveVr` and `immersiveAr` through the WebXR API of the browser, while the runtime `inline` keeps the sessions inside the window. It answers `prompt` for a mode that the device runs, since the browser asks the person before a session starts, `denied` when the browser refuses WebXR to the page, and `unsupported` with the reason otherwise: a page outside a secure context, a browser without WebXR, a permissions policy that turns off `xr-spatial-tracking`, an app that draws through WebGPU in a browser without `XRGPUBinding`, the binding of WebXR and WebGPU, and an app that runs in the Worker mode, since browsers offer WebXR only to pages.

The site of an app whose `xr.modes` names immersive modes allows `xr-spatial-tracking` for its own origin in the `Permissions-Policy` that its `headers.json` names, together with the origins that `platforms.web.policy` adds, and a page that another page holds in a frame also needs `allow="xr-spatial-tracking"` on that frame. A secure context is a page served over HTTPS or from `localhost`. So a headset that opens a site that `haylen serve` serves from another machine of the local network reaches it over plain HTTP and gets no WebXR, and the site reaches the headset over HTTPS, or through a port of the headset that leads to this machine, such as `adb reverse tcp:8000 tcp:8000` for a headset that runs Android, so the page loads from `localhost`.

A browser starts a session only right after a click, a tap or a key of the person, so the app asks for it when the person presses a button, and the session is `denied` with that sentence otherwise. The space that the app names is a required feature of the session and every other space is optional, so `locate` finds each space that the browser grants. The features of a session take the camelCase names of the engine, which the page turns into the names of WebXR with dashes and back, such as `handTracking` for `hand-tracking`, and a space is a feature under its name of the engine, such as `stage` for `bounded-floor`.

```lua
local async = require('async')
local xr = require('haylen.xr')

-- The button of the scene calls this function from its press, so the browser starts the session.
function Scene:enterHeadset()
    async.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        if failure then
            self.status.text = message
            return
        end

        self.session = session
    end)
end
```

The component [`ui.xrButton`](../lua-api/ui.md#uixrbuttonproperties) does the same with a button of its own, which also shows where the browser runs no session and closes the session that is open.

The session draws through the graphics API of the app, and asks the browser for the optional feature `layers`, which composition layers need. With WebGL2, a session whose browser granted the feature takes a projection layer of `XRWebGLBinding` with a texture for the eyes, and a session without it takes an `XRWebGLLayer` of the WebGL2 context of the window, whose framebuffer holds the eyes side by side, both without antialiasing and without the depth of the eyes, since the 3D renderer resolves its own images into them. With WebGPU, the session asks the browser for the feature `webgpu` and takes a projection layer of `XRGPUBinding` from the WebGPU device of the canvas, with a color texture of the format that the binding prefers and a depth texture of `depth32float` for each eye, which the browser reads to reproject the frame between the `depthNear` and `depthFar` of the render state, which the session takes from the camera that draws the views. The page asks the adapter of WebGPU for one that WebXR can draw with, `xrCompatible`, only where the browser has `XRGPUBinding`, and an app that removes the plugin `haylen.xr` in the `engine` section of its `haylen.json` gets a plain adapter. The composition layers are the quad, cylinder, equirect and cube layers of the binding, which the session lists after its projection layer in the order the app added them and whose images the binding hands out in every frame, a texture of WebGL2 or of WebGPU, or a cube texture for a cube. The scale of the views reaches the browser through `requestViewportScale` of each view, and the foveation through `fixedFoveation` of the layer, where the browser and the device have them. The poses of a frame are those of the animation frame that the browser gives, since WebXR offers no later pose before the frame is sent.

While a session shows, its animation frames play the frames of the app, since a headset may give the page no other frames, and the views of each frame come from the pose of the viewer in the space of the session, with the field of view of each eye and the size of its viewport. A hidden session gives the frames back to the page. The sources of input are the `inputSources` of the session, each with its target ray space and its grip space located in the space of the session in every animation frame, and the buttons and axes of its gamepad where the gamepad has the mapping `xr-standard`. The select and the squeeze of a source without a gamepad, such as the gaze or a tap on the screen, come from the events `selectstart`, `selectend`, `squeezestart` and `squeezeend`. A source is a hand where the browser gives it an `XRHand`. The motor of a controller runs through `pulse` of its haptic actuator, or `playEffect` of its vibration actuator where the browser offers that one. The frame rates of the session are the ones that the browser offers, and the device takes one of them asynchronously. The bounds are the `boundsGeometry` of the space `bounded-floor`, which the session reports once it runs and again after each `reset` of that space.

A session of WebXR grants neither `bodyTracking` nor `faceTracking`, so `session.body` and `session.face` stay untracked. WebXR has no face tracking at all, and its draft for the body gives the turns of the joints without the pose that they count from, so nothing tells how an avatar would follow them. A session that requires one of the two features fails, and an app that names them in `optional` runs without them.

The runtime publishes what the browser tracks in every animation frame. A hand comes from the `XRHand` of a source, with the 25 joints of WebXR, where the palm is halfway along the metacarpal of the middle finger, and its pinch from the gap between the tips of the thumb and the index finger. The planes come from the `detectedPlanes` of the frame, with the feature `planeDetection`, the meshes from its `detectedMeshes`, with the feature `meshDetection`, and the anchors from its `trackedAnchors`, with the feature `anchors`, under which `session:addAnchor` makes an anchor through `createAnchor` of the frame. A session without the feature `anchors` keeps the anchors of the app where the app put them. With the feature `hitTest`, which is `hit-test` in WebXR, `session:addHitTest` asks the browser for a source of hit tests through `requestHitTestSource` with the ray and the kinds of the app, the planes, points and meshes that WebXR names entity types, and the page publishes its results in every animation frame, nearest first, each of the kind `surface`, since a browser does not tell what a ray met. A session without the feature raises its sentence, and a ray that meets only the depth of the room is a kind that a browser does not find. The labels of the browser, such as `wall` or `ceiling`, keep their names, with dashes turned into the names of the engine. The blend mode is the `environmentBlendMode` of the session, which the browser picks.

The web module of a plugin reaches WebXR through `context.xr` of its `HaylenPluginContext`: `context.xr.addFeatures(names, {required})` adds features of WebXR by their names in WebXR to every session that the page asks for, optional by default, and `context.xr.on('frame', listener)` calls the listener with `{session, frame, space}` in every animation frame of a session, before the engine plays its frame, so a plugin reads a module of WebXR that the engine does not read, such as the light of the world or the depth of the room. Both return a connection whose `disconnect()` ends what they added, and both end with the plugin.

```js
export default class LightEstimation {
    start(context) {
        context.xr.addFeatures(['light-estimation']);
        context.xr.on('frame', ({ frame }) => this.read(frame));
    }
}
```
