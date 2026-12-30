# 📖 `haylen.video`

The module `haylen.video` plays video files of the package into a texture, with their sound through the mixer and a bus of [`haylen.audio`](audio.md). Sprites, UI images, materials and anything else that draws a texture show the picture. Use it for intros, cutscenes, tutorials, animated backgrounds and menus. The [video guide](../graphics/video.md) explains how a video reaches the screen and what each platform plays.

```lua
local video = require('haylen.video')
```

Every platform decodes with its own decoder, so a video plays the formats that the platform plays, and the engine ships no decoder of its own. The decoder opens on the I/O pool and decodes a few frames and a little sound ahead of the playback on the task pool. So neither opening nor decoding ever holds a frame up, and the texture changes once per frame at most. A video plays on real time, so the time scale never changes its speed, while its process mode decides whether the pause of the game holds it.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local video = require('haylen.video')
local viewport = require('haylen.viewport')

scene.push({
    enter = function(self)
        self.intro = video.load('videos/intro.mp4', {autoplay = true, owner = self})
        self.intro:on('complete', function() scene.replace(require('scenes.menu')) end, {owner = self})
    end,
    render = function(self)
        local area = viewport.visibleRect()
        graphics2d.beginScreen()
        graphics2d.draw(self.intro.texture, area.x, area.y, {width = area.width, height = area.height, pivotX = 0, pivotY = 0})
    end,
})
```

## Functions

### video.load(file, options)

Returns a [`Video`](#video) of `file`, a [`VideoFile`](#videofile) that [`assets.load`](assets.md#assetsloadpath-type-options) returned or the path of a file relative to `content/`. A path loads the asset `video` of the file at once, through [`haylen.assets`](assets.md), so a file of the [content](content.md) that is not on the device yet fails with the error of the asset, and `video.loadAsync` downloads it first. The video opens its decoder in the background and reports `ready` once it can play, or `error` when it cannot. The video lives until its owner ends or `clip:release()` releases it. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `autoplay` | boolean | `false` | Plays as soon as the video is ready. |
| `loop` | boolean | `false` | Plays again from the start at the end, without `complete`. |
| `speed` | number | `1` | The speed of the playback, from 0.25 to 4. The sound plays faster and higher, or slower and lower, with it. |
| `volume` | number | `1` | The volume of the sound, zero or more. |
| `muted` | boolean | `false` | Silences the sound and keeps the volume. |
| `bus` | string | `'music'` | The bus of [`haylen.audio`](audio.md) that the sound plays on, which an app that removes the plugin `haylen.audio` ignores. |
| `processMode` | string | `'inherit'` | Whether the pause of the game holds the video, its picture and its sound. The modes `'inherit'` and `'pausable'` hold it, `'whenPaused'` plays only while the game is paused, `'always'` never holds it and `'disabled'` always does. |
| `target` | Texture | none | A flat [`dynamic` texture](graphics.md#graphicsnewtexturewidth-height-options) that shows the picture in place of one of the video, such as one that repeats and keeps mipmaps. It keeps the pixels it holds until the first frame, and takes the size of the video with it. |
| `owner` | table or userdata | the default owner | Releases the video when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. |

A path that no asset loads raises the error of the asset, such as `The package file "<package>/content/<path>" was not found.`, an unknown option raises `Unknown option "<key>".`, and a bus that the mixer does not have raises `The audio bus "<bus>" does not exist. Add it with "audio.addBus" first.`. A speed out of range raises `The speed of a video must be from 0.25 to 4.`, and a negative volume raises `The volume of a video must be zero or positive.`. A `target` of another kind raises `A video shows only in a flat texture whose pixels change in place, and not in a view of another texture. Make the texture with the option "dynamic".`.

```lua
local video = require('haylen.video')

local background = video.load('videos/sea.mp4', {autoplay = true, loop = true, muted = true, bus = 'ambience', processMode = 'always'})
```

### video.loadAsync(file, options)

Takes the arguments of `video.load` and returns a promise. A path loads the asset `video` of the file in the background, so a file of the content that is not on the device downloads first. The promise resolves with the `Video` once it is ready, or rejects with the reason it failed, such as the error of an asset that did not load. The `owner` of the options also owns the call, and the options take one key of the call, which `video.load` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

An owner or a cancellation that ends before the video is ready releases the video, and the promise rejects with the code `cancelled` and the message `The call "video.loadAsync" was cancelled.`, which never stops the app. A video that cannot play rejects it with the failure of the [`error` event](#events).

```lua
local async = require('async')
local video = require('haylen.video')

async.spawn(function()
    local cutscene, failure = video.loadAsync('videos/ending.mp4'):await()
    if cutscene then
        cutscene:play()
    else
        print(failure)
    end
end)
```

### Platforms

Each platform decodes videos with the decoder of its system, which this table lists. A plugin of the app adds a format with a decoder of its own, which opens the files whose first bytes it recognizes before the decoder of the system, as [video formats of plugins](../graphics/video.md#video-formats-of-plugins) describes.

| Platform | Decoder |
| --- | --- |
| macOS, iOS, iPadOS, tvOS and Mac Catalyst | AVFoundation, through an asset reader that decodes the picture and the sound of the file. It reads the file from the package by range, so a video in a zip or a protected release plays without a copy on disk. It plays what AVFoundation plays, such as H.264, HEVC and ProRes in MP4 and QuickTime files with AAC sound. |
| Android | MediaExtractor and MediaCodec of the NDK, through a media data source that reads the file from the package by range, with the decoders of the device, such as H.264, HEVC, VP8, VP9 and AV1 in MP4, WebM and Matroska files with AAC, Opus or Vorbis sound. The picture decodes into the surface of an image reader, in the flexible YUV 4:2:0 that the engine asks the decoder for, whose images describe their planes, so the engine turns them into RGBA whatever plain layout the decoder of the device writes. Without that request some decoders write layouts of their own, such as the compressed pictures of Exynos decoders and the private ones of MediaTek decoders, which no plane describes. The media data source came with Android 9, so Android 8.1 reports `error` with the code `unsupported`. |
| Web | A video element of the page that nothing shows, made from the bytes of the file, which plays what the browser plays, such as H.264 in MP4 and VP9 and AV1 in WebM. The element keeps the clock, the engine copies its newest picture through a canvas, and its sound goes through an `AudioWorklet` into the mixer of the engine. A browser that refuses sound before the user interacted with the page plays the video muted until the first tap, click or key, and a page without sound plays it silent. The whole file reaches the element as a `Blob`, which the browser keeps outside the memory of the app. |
| Windows | The source reader of Media Foundation, through a COM stream that reads the file from the package by range, which plays what Windows plays, such as H.264 and HEVC in MP4 with AAC sound. The runtime loads Media Foundation while it runs, since the N editions of Windows leave it out. There every other part of an app works, and `video.load` reports `unsupported` with the sentence that says how to add the Media Feature Pack. |
| Linux | GStreamer 1, which the runtime loads while it runs, with an app source that reads the file from the package by range and `decodebin`, which picks the decoders that the system has, the hardware ones of VA-API first. It plays what the plugins of the system play, such as H.264 in MP4 with AAC sound through the libav plugins. On a system without GStreamer, or without the plugins of the format, `video.load` reports `error` with the code `unsupported` and a sentence that names the packages to install. |

## Video

A `Video` is a video file that plays into a texture. The functions `video.load` and `video.loadAsync` return it. Two video values compare equal with `==` when they refer to the same video. A video holds its file, so in development a change of the file opens the video again at the time it shows, playing or paused as it was, with its last frame on screen until the frame of that time arrives, and without a second `ready`. A video that failed tries the changed file again.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | read | The picture, transparent until the first frame shows, or the `target` of the options. It keeps its handle when the video loops or seeks. |
| `file` | [`VideoFile`](#videofile) or `nil` | read | The file the video plays, or `nil` while the asset of its path still loads in the background. |
| `width`, `height` | integer | read | The size of the upright picture in pixels, whichever way the file stores it, 0 until the video is ready. |
| `duration` | number | read | The length in seconds, 0 until the video is ready. |
| `time` | number | read and write | The time the playback is at, in seconds. It stops at the duration, where the video waits for its last frame before it ends, so it never depends on how fast the decoder runs. Writing it seeks: the playback moves to that time, kept within the video, and shows its frame as soon as it is decoded. A time that is not finite raises `The time of a video must be a finite number of seconds.`. |
| `playing` | boolean | read | Whether the video plays. |
| `seeking` | boolean | read | Whether the picture of the time that the video opened at or moved to is still to come. |
| `completed` | boolean | read | Whether the video played to its end. |
| `state` | string | read | `'loading'`, `'ready'` or `'failed'`. |
| `failure` | table or `nil` | read | Why the video failed, as the table `{code, message, data}` that the [`error` event](#events) hands over. |
| `frameCount` | integer | read | How many frames the texture has shown. |
| `loop`, `speed`, `volume`, `muted` | | read and write | As the options of `video.load` describe, with the same errors. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local video = require('haylen.video')

local clip = video.load('videos/tutorial.mp4', {autoplay = true})

scene.push({
    update = function(self, dt)
        if clip.state == 'failed' then
            print(clip.failure.code, clip.failure.message)
        end
        clip.speed = clip.playing and 1.5 or 1
        clip.volume = 0.8
        clip.muted = false
        clip.loop = not clip.completed
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(clip.texture, 100, 100, {width = clip.width / 2, height = clip.height / 2, pivotX = 0, pivotY = 0})
        graphics2d.drawText(nil, string.format('%.1f of %.1f seconds, frame %d', clip.time, clip.duration, clip.frameCount), 100, 60)
    end,
})
```

### clip:play()

Plays from the current time, or from the start once the video ended. A video that is still loading plays once it is ready.

```lua
local video = require('haylen.video')

local clip = video.load('videos/trailer.mp4')
clip:play()
```

### clip:pause()

Pauses the playback where it is. A paused video shows the frame of its time.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local video = require('haylen.video')

local clip = video.load('videos/trailer.mp4', {autoplay = true})

scene.push({
    update = function(self, dt)
        if input.keyPressed('space') then
            if clip.playing then
                clip:pause()
            else
                clip:play()
            end
        end
    end,
})
```

### clip:follow(seconds)

Moves the playback to the time `seconds` that another clock gives, such as an animation, a slider or the clock of a match. Call it in every frame, and leave the video paused. A time past the end starts again from the start of a video that loops, and stays at the end of any other. The video shows the next frames as they decode while the time moves ahead in small steps, and it seeks when the time jumps. It seeks once at a time: a new jump waits for the picture of the one before, so a slider that a person drags shows pictures on the way. A time that is not finite raises `A video follows a finite number of seconds.`.

```lua
local scene = require('haylen.scene')
local video = require('haylen.video')

scene.push({
    enter = function(self)
        self.elapsed = 0
        self.clip = video.load('videos/lesson.mp4', {muted = true, owner = self})
    end,
    update = function(self, dt)
        self.elapsed = self.elapsed + dt * 0.5
        self.clip:follow(self.elapsed)
    end,
})
```

### clip:on(event, fn, options)

Calls `fn` every time the video reports `event`, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. The [events](#events) section lists the events and what their listeners receive. The table `options` may hold an `owner`, and the listener ends with it, like the listeners of [`haylen.events`](events.md#owners). Without an `owner`, a listener that a module adds at its top level in development belongs to that module, so a reload of the module ends it. Other keys raise `Unknown option "<key>".`, and an unknown event raises `The video has no event "<event>". Its events are "ready", "complete" and "error".`.

```lua
local video = require('haylen.video')

local trailer = video.load('videos/trailer.mp4')
trailer:on('ready', function() trailer:play() end)
trailer:on('error', function(error)
    print(error.code, error.message)
end)
```

### clip:release()

Stops the video and its sound for good. The texture keeps the last frame it showed, and a later `play` or `follow` and a later write of `time` raise `The video was released, so it no longer plays.`.

```lua
local video = require('haylen.video')

local clip = video.load('videos/intro.mp4', {autoplay = true})
clip:on('complete', function()
    clip:release()
end)
```

## VideoFile

A `VideoFile` is the asset `video` of a file of the package, which [`assets.load`](assets.md#assetsloadpath-type-options) and [`assets.loadAsync`](assets.md#assetsloadasyncpath-type-options) return for the extensions `.mp4`, `.m4v`, `.mov` and `.webm`, or for any file with the type `'video'`. It holds no decoded frame, since a video streams its file from the package as it plays, so loading it only brings the file onto the device and keeps it there while a value or a video holds it. Many videos may play one file at once, each at its own time. Its one property, `path`, is the path of the file relative to `content/`, and two values of one file compare equal with `==`.

```lua
local assets = require('haylen.assets')
local video = require('haylen.video')

local file = assets.load('videos/waves.mp4')
local left = video.load(file, {autoplay = true, loop = true, muted = true})
local right = video.load(file, {autoplay = true, loop = true})
right.time = 2
print(file.path, left.file == right.file)
```

A clip that the app keeps in its [storage](storage.md#addresses) streams from there by its address:

```lua
local video = require('haylen.video')

local replay = video.load('storage://recordings/goal.mp4', {autoplay = true})
print(replay.file.path) -- storage://recordings/goal.mp4
```

A `VideoFile` also comes from bytes that the app holds, such as a clip that a plugin returned, through [`assets.decode`](assets.md#assetsdecodename-bytes-type-options) and `assets.decodeAsync`. Its videos stream from those bytes, which the file keeps while a value or a video holds it, and its `path` is the name that the app gave it.

## Events

The method [`clip:on`](#cliponevent-fn-options) listens to these events, which reach Lua on the frame thread.

| Event | When | Data |
| --- | --- | --- |
| `ready` | The video opened, so its size and duration are known, and its first frame shows once it decoded. | None. |
| `complete` | The video played to its end without `loop`. | None. |
| `error` | The video cannot play. | The table `{code, message, data}`. The `code` is `'unsupported'` on a platform without a decoder of video files, the code of the [asset](assets.md) for a file that did not load, and `'failed'` for a file the platform cannot decode or that breaks while it plays, and for a video that opens or grows larger than a texture of the GPU holds, whose message is `The video is <width> by <height> pixels, larger than the <size> pixels that a texture of this GPU holds on each side.`. |

```lua
local video = require('haylen.video')

local clip = video.load('videos/intro.mp4', {autoplay = true})
clip:on('error', function(error)
    if error.code == 'unsupported' then
        print('This platform plays no video, so the intro is skipped.')
    end
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | The options of `video.load`, `video.loadAsync` or `clip:on` hold another key. |
| `The speed of a video must be from 0.25 to 4.` | The option or property `speed` is out of range. |
| `The volume of a video must be zero or positive.` | The option or property `volume` is negative. |
| `The time of a video must be a finite number of seconds.` | The property `time` got a number that is not finite. |
| `A video follows a finite number of seconds.` | The time of `clip:follow` is not finite. |
| `A video shows only in a flat texture whose pixels change in place, and not in a view of another texture. Make the texture with the option "dynamic".` | The option `target` of `video.load` or `video.loadAsync` is a texture of another kind. |
| `The audio bus "<bus>" does not exist. Add it with "audio.addBus" first.` | The option `bus` of `video.load` or `video.loadAsync` names a bus that the mixer does not have. |
| `The video was released, so it no longer plays.` | The method `clip:play` or `clip:follow` ran, or `time` was written, after `clip:release`. |
| `The video has no event "<event>". Its events are "ready", "complete" and "error".` | The method `clip:on` names another event. |
