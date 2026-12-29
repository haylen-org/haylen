# 🧩 Common problems

This page lists the problems that people meet most often in 2D games and apps. Each row names the option or the function that solves the problem, links the page that explains it, and gives the code of the test that shows it in the [test project](../../samples/tests/README.md). A row without a code has nothing that a person could see in a moment, so the linked page explains it alone.

To open a test, run the test project with its code:

```sh
haylen app run samples/tests --target player -- --test CAM-016
```

Physics has a table of its own with many more details, from fast bodies that pass through walls to ragdolls that get stuck. Read [common problems and their solutions](physics.md#common-problems-and-their-solutions) of the physics guide.

## Pictures

| Problem | Solution | Test |
| --- | --- | --- |
| Pixel art looks blurry or uneven | The texture filter `'nearest'`, which `graphics.textureFilter` of `haylen.json` sets for the whole app, with the scaling `'pixelPerfect'`, or a [pixel canvas](../lua-api/graphics2d.md#graphics2dnewpixelcanvaswidth-height-options) | `CAM-016`, `ORI-004` |
| Pixel art jitters while the camera moves slowly | The `pixelSnap` of a [camera](graphics.md#cameras-and-parallax), or a pixel canvas, which also scrolls smoothly | `CAM-012`, `CAM-016` |
| Sprites shimmer when they draw small | The [`mipmaps`](../graphics/rendering.md#textures-and-atlases) of a texture, which the filter `'linear'` turns on | `CAM-004` |
| Dark lines surround a sprite that is scaled | Nothing to do: a texture with the filter `'linear'` [spreads its colors](../graphics/rendering.md#textures-and-atlases) into its transparent pixels | |
| A sprite shows a line of its neighbor in the atlas | The `padding` and `extrude` of an [atlas built at run time](animation.md#atlases-at-run-time), while every sprite reads only inside its own region | `SPR-017` |
| Thin lines show between the tiles of a map | Nothing to do at full size. A map that draws small needs a [gutter around each tile](tiled.md#tiles-painted-in-high-definition) | `TLD-001` |
| A nine-slice shows lines or wrong pieces | Nothing to do: every piece reads only inside its own [region](graphics.md#nine-slices) | `NSL-006`, `NSL-007` |
| Two sprites on one row swap places from frame to frame | The [`sortId`](graphics.md#draw-order) of a draw | `SPR-006` |
| Smooth gradients show bands | The `dither` of the [post-processing](graphics.md#post-processing) of a canvas | `EFX-005` |
| Small text looks soft | The [`pixelSnap`](../graphics/text.md#sharp-small-text) of a text style | `TXT-013` |
| Sprites jitter far from the origin | A [local origin](graphics.md#performance-guidance) near the player | |
| The screen has another shape than the design | The [scaling](graphics.md#design-units-and-the-viewport) of the viewport | `ORI-004` |
| A dense screen costs too many pixels | [`window.maxPixelDensity`](../graphics/rendering.md#pixel-density) | `PLT-012` |

## Frames and speed

| Problem | Solution | Test |
| --- | --- | --- |
| The picture tears, or the wait for the display adds delay | [`window.setVsync`](../lua-api/window.md#windowsetvsyncenabled) | `PLT-011` |
| Motion is uneven although the frame rate is steady | Nothing to do: the time of a frame is a whole number of [refreshes of the display](../core/architecture.md#frame-rate) | `PLT-011` |
| The app needs less power or an even lower rate | [`window.setFrameRate`](../lua-api/window.md#windowsetframerateframespersecond), which changes the rate while the app runs | `PLT-011` |
| Motion depends on the frame rate | [Fixed steps](../core/lifecycle.md#fixed-steps), and [`m.dampFactor`](../lua-api/math.md#mdampfactorrate-dt) for smoothing | `INP-010` |
| A slow frame makes the next ones slower | [`maxFixedSteps`](../core/lifecycle.md#fixed-steps), 8 by default | |
| A long session drifts | [`m.wrapAngle`](../lua-api/math.md#mwrapangleradians) for angles that only grow, while the clock of the app counts in 64 bits | |
| Too many draw calls | [Batching](graphics.md#batching), with the draw calls and the reasons that split a batch in the [statistics](graphics.md#measuring-a-frame) | `SPR-004`, `SPR-019` |
| Too many layers cover the same pixels | [`graphics2d.setDebugView('overdraw')`](../lua-api/graphics2d.md#graphics2dsetdebugviewname) shows where | `STR-001` |
| A large world draws what nobody sees | [`graphics2d.canvasBounds`](../lua-api/graphics2d.md#graphics2dcanvasbounds) with a [spatial structure](spatial.md), and tile layers, node trees and Tiled maps, which skip it by themselves | `ALG-009`, `STR-003` |
| Moving many objects from Lua is slow | [Float buffers and bulk calls](../core/lua.md#performance) | `STR-001` |
| Garbage makes a frame late | The collector frees garbage in [small steps](../core/lua.md#performance), and pools and buffers make none | `SPR-007` |
| The first draw of a shader stops the app | Nothing to do: every shader compiles [in the background](../graphics/shaders.md#load-time) once its file is read | `SHD-007` |

## Input

| Problem | Solution | Test |
| --- | --- | --- |
| A key stays held after the window loses the focus | Nothing to do: every key, button and touch [ends there](../input/input.md#frame-timing) | `INP-001` |
| Three keys held together do not all arrive | Most keyboards cannot report every combination, so let the person [change the keys](../input/input.md#remapping) | `INP-001`, `INP-007` |
| Each maker of gamepads orders the buttons in its own way | Nothing to do: each platform gives its gamepads in one [standard layout](../input/input.md#gamepads), named by place | `INP-005` |
| A stick moves although nobody touches it | [`input.setGamepadDeadzone`](../lua-api/input.md#inputsetgamepaddeadzonedeadzone) | `INP-005` |
| A press gets lost or counts twice in fixed steps | [`input.stepPressed`](../lua-api/input.md#inputsteppressedaction) and [`input.consumePress`](../lua-api/input.md#inputconsumepressaction) | `INP-010` |
| A jump pressed just before landing is ignored | The `buffer` of an [action](../input/input.md#frame-timing) | `INP-010` |
| Code for a mouse does not run on a touch screen, or the other way | [`input.setTouchAsMouse` and `input.setMouseAsTouch`](../input/input.md#touch) | `INP-002`, `INP-003` |
| The interface and the game read the same keys | The [play area](../input/input.md#the-play-area) of a GUI | `GUI-016` |
| The app answers late | The [time of an input](../input/input.md#the-time-of-an-input) tells how late | `PLT-014` |

## Interface

| Problem | Solution | Test |
| --- | --- | --- |
| Text and buttons are too small on a phone | The scale mode [`'physical'`](../ui/ui.md#scale-and-screen-density) | `GUI-026` |
| A notch or a rounded corner covers a control | The [safe area](../ui/ui.md#the-safe-area), which every GUI respects | `SAF-001`, `SAF-004` |
| The keyboard of the system covers a field | Nothing to do: the GUIs [rise above it](../ui/ui.md#text-entry) | `GUI-018` |
| A translated text does not fit | [Text that shrinks to fit](../graphics/text.md#fitting-text-in-a-box), and the [pseudo translation](../lua-api/localization.md#localizationsetpseudoenabled) that finds such texts early | `TXT-014`, `LOC-008` |
| The language reads from right to left | [Mirrored interfaces](../ui/ui.md#complex-scripts-and-right-to-left-interfaces) | `LOC-009` |
| A plural or a number is wrong in another language | [Plurals](../core/localization.md#plurals-and-placeholders) and [numbers, dates and lists](../core/localization.md#numbers-dates-and-lists) | `LOC-003`, `LOC-010` |
| A gamepad or a remote cannot reach a control | [Focus navigation](../ui/ui.md#move-the-focus-with-every-device) | `GUI-016` |

## Sound

| Problem | Solution | Test |
| --- | --- | --- |
| A sound starts late | The [`audio.latency`](../audio/audio.md#loudness-and-latency) of `haylen.json` | `AUD-009` |
| One sound plays too many times at once | [`audio.setLimit`](../lua-api/audio.md#audiosetlimitsound-limit) | `AUD-008` |
| A sound clicks when it stops | Nothing to do: every stop [fades for a moment](../audio/audio.md#voices) | `AUD-002` |
| Music pauses where it repeats | The [`loopStart` and `loopEnd`](../audio/audio.md#intro-loops) of a voice | `AUD-001` |
| Many sounds together distort | Nothing to do: a [limiter](../audio/audio.md#loudness-and-latency) sits on the `master` bus | `AUD-009` |
| Sound goes on in the background or stops after a call | Nothing to do: the [session](../audio/audio.md#sessions-and-interruptions) stops and resumes it | `AUD-006` |
| A web page starts silent | The event [`audioUnlocked`](../audio/audio.md#loudness-and-latency), since browsers wait for the first touch or key | `AUD-009` |

## Loading and saving

| Problem | Solution | Test |
| --- | --- | --- |
| Loading stops the picture | [Preload groups](../content/loading.md#preload-groups) and asynchronous loads | `SCN-003` |
| A large picture uploads in one long frame | Nothing to do: asynchronous loads upload within a [budget for each frame](../core/lifecycle.md#loading-preloading-and-errors) | `SCN-003` |
| A world does not fit in the memory | [Streaming the maps of a world](tiled.md#streaming-a-large-world) | `STR-003`, `TLD-012` |
| A crash leaves a broken save | Nothing to do: every [slot keeps a backup](../core/storage.md#save-slots) | `FIL-004` |
| An update cannot read older saves | [Versions and migrations](../core/storage.md#versions-and-migrations) | `FIL-007` |
| Two devices hold different saves | [Copies on other devices](../core/storage.md#copies-on-other-devices) | `FIL-007` |
| The system ends the app in the background | [`storage.setResumeState`](../core/storage.md#the-resume-state) | `FIL-008` |

## The app as a whole

| Problem | Solution | Test |
| --- | --- | --- |
| Something moves while the game is paused | [Process modes](../core/lifecycle.md#pause-and-process-modes) | `EVT-006` |
| The device runs out of memory | The event [`lowMemory`](../core/lifecycle.md#memory-quitting-and-device-changes) | `PLT-006` |
| A saved file loses the place in the app | [Hot reload](../core/lua.md#hot-reload), which keeps the state | `DEV-001` |
| Nobody knows why a shipped app stopped | [Breadcrumbs and `debug.lastCrash`](../lua-api/debug.md#crashes-and-breadcrumbs) | `DEV-010` |
| The cause of a wrong picture is invisible | The [debug drawings](graphics.md#debug-drawings) and the [inspector](../lua-api/debug.md#inspector) | `DEV-011` |
