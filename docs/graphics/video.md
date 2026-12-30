# 🎬 Video

This guide explains how an app plays video files with the module `haylen.video`: what a video is in Haylen, how a file goes from the package to the screen without holding up a frame, how to draw the picture and route the sound, how a video follows the pause of the game and its owner, which formats each platform plays and what to do where a platform plays none. The [`haylen.video` reference](../lua-api/video.md) lists every function, property, event and error.

## A video is a texture

A video in Haylen is not a window or a player of its own. It is a [`Video`](../lua-api/video.md#video) object that writes its current picture into a texture, and the app draws that texture like any other. So an intro covers the screen as a sprite, a tutorial clip shows inside a card of the UI, a menu has an animated background, and a monitor in a game level plays a clip on a shape with rounded corners. The same texture may draw several times in one frame.

The sound of the video plays through the mixer of [`haylen.audio`](../audio/audio.md), on a bus that the app picks, so the music volume of the settings also turns down the sound of a cutscene. In an app that removes the plugin `haylen.audio`, a video plays as a file without a sound track, and its option `bus` names nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local video = require('haylen.video')

scene.push({
    enter = function(self)
        self.clip = video.load('videos/lighthouse.mp4', {autoplay = true, loop = true, owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawShape({80, 60, 480, 270}, {radius = 16, texture = self.clip.texture})
    end,
})
```

## From the file to the screen

Video decoding is heavy work, so the engine keeps it off the frame thread. These steps run for each video.

1. [`video.load`](../lua-api/video.md#videoloadfile-options) takes the file as the asset `video` of [`haylen.assets`](../lua-api/assets.md), a [`VideoFile`](../lua-api/video.md#videofile), and returns at once with a video in the state `'loading'`. The asset reads nothing of the file, which streams as the video plays, and it follows the rules of the [content](../content/loading.md) like every asset: a file that is not on the device yet fails a synchronous load, and [`video.loadAsync`](../lua-api/video.md#videoloadasyncfile-options) downloads it first.
2. The decoder of the platform opens the file on the I/O pool, the threads of the engine for slow input and output. The native decoders read the file from the package by range, so a video inside a zip or a protected release plays without a copy on disk, while a browser receives the whole file.
3. Once the decoder knows the size and the length, the video reports the event `ready`.
4. While the video plays, the task pool decodes a few frames and a little sound ahead of the current time.
5. On the frame thread, the video only picks the frame of its current time and hands it to the texture, at most once per frame. The decoded sound goes into the mixer.

The engine ships no decoder. Each platform decodes with its own media framework, which knows the video hardware of the device and adds nothing to the size of the app. The cost is that the formats differ from one platform to another, as [Formats and platforms](#formats-and-platforms) explains.

A video that loads while a scene shows needs no special care. To start a scene only once its clip is ready, load it with [`video.loadAsync`](../lua-api/video.md#videoloadasyncfile-options) in the `load` hook of the scene, which awaits the promise behind the loading view.

```lua
local scene = require('haylen.scene')
local video = require('haylen.video')

local Cutscene = {}

function Cutscene:load(context)
    local clip, failure = video.loadAsync('videos/ending.mp4', {owner = self}):await()
    self.clip = clip
    self.failure = failure
end

function Cutscene:enter()
    if self.clip then
        self.clip:play()
    end
end

scene.push(Cutscene)
```

## Changes of the file in development

A video holds its file, so in development a change of the file reaches every video that plays it. The assets report that the file reloaded, and the video plugin opens each of those videos again at the time it shows, playing or paused as it was. Its last frame stays on screen until the frame of that time arrives, and it reports no second `ready`. A video that failed, such as a file that the platform could not decode, tries the changed file again.

```lua
local video = require('haylen.video')

local loop = video.load('videos/menu-loop.mp4', {autoplay = true, loop = true, muted = true})
loop:on('error', function(error)
    print('Save the video again to retry it: ' .. error.message)
end)
```

## Drawing the picture

The [`texture`](../lua-api/video.md#properties) of a video stays the same object for the whole life of the video, through loops and seeks, so the app may keep it in a variable or hand it to the UI once. It is transparent until the first frame shows. The properties `width` and `height` give the size of the picture in pixels once the video is ready, which the app uses to keep the shape of the picture when it fits it into an area. A phone held upright records its pictures lying on their side and notes in the file how far they turn. Haylen turns them on every platform, so the texture and its size are always those of the upright picture.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local video = require('haylen.video')
local viewport = require('haylen.viewport')

local function fit(clip, area)
    if clip.width == 0 then
        return nil
    end
    local scale = math.min(area.width / clip.width, area.height / clip.height)
    local width, height = clip.width * scale, clip.height * scale
    return area.x + (area.width - width) / 2, area.y + (area.height - height) / 2, width, height
end

scene.push({
    enter = function(self)
        self.intro = video.load('videos/intro.mp4', {autoplay = true, owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        local x, y, width, height = fit(self.intro, viewport.visibleRect())
        if x then
            graphics2d.draw(self.intro.texture, x, y, {width = width, height = height, pivotX = 0, pivotY = 0})
        end
    end,
})
```

A [`ui.videoView`](../lua-api/ui.md#uivideoviewproperties) shows a video file in the UI with a button that plays and pauses it and a track of its playhead, and loads, plays and closes the video by itself. To show the texture of a video that the app plays itself inside the UI, give its texture a name with [`ui.addImage`](../lua-api/ui.md#uiaddimagename-source-options) and use that name in an [`ui.image`](../lua-api/ui.md#uiimageproperties), the same way a minimap shows a render target. The property `aspectRatio` of a node keeps a frame of `16 / 9` whatever width the layout gives it. The option `owner` takes the name away with the screen that showed the video.

```lua
local ui = require('haylen.ui')
local video = require('haylen.video')

local clip = video.load('videos/how-to-jump.mp4', {autoplay = true, loop = true, muted = true})
ui.addImage('@tutorial', clip.texture)

ui.mount(ui.column{gap = 12,
    ui.label{text = 'Press the button to jump.'},
    ui.image{image = '@tutorial', aspectRatio = 16 / 9, radius = 12},
})
```

The texture of a video is a texture like any other, so a material of 3D takes it as its `baseColorTexture` and plays the video on a surface, such as the screen of a room, and the background of a 3D camera takes it as its image, fitted to the view or around it as a panorama. A video of 180 or 360 degrees plays around the camera through the `projection` of the background, and a stereo video gives each eye its half through the `layout` of the background or the `imageLayout` of a material, as the [guide of cameras](../3d/cameras.md#panoramas-around-the-view) explains.

```lua
local graphics3d = require('haylen.graphics3d')
local video = require('haylen.video')

local tour = video.load('videos/museum-360.mp4', {autoplay = true, loop = true})
local camera = graphics3d.newCamera({clear = 'image', background = {image = tour.texture, projection = 'equirect360'}})
```

The option `target` of [`video.load`](../lua-api/video.md#videoloadfile-options) plays the video in a texture that the app made. Use it when the picture needs a sampling of its own, such as a clip that repeats across a wall and stays sharp from far with mipmaps, or a still picture that shows until the first frame. The texture is flat and `dynamic`.

```lua
local graphics = require('haylen.graphics')
local video = require('haylen.video')

local wall = graphics.newTexture(1280, 720, {dynamic = true, fill = '#FF203040', wrap = 'repeat', filter = 'linear', mipmaps = true})
local waves = video.load('videos/waves.mp4', {autoplay = true, loop = true, muted = true, target = wall})
```

A glTF file of `KHR_texture_video` carries videos in its materials, which the copies of the [model](../3d/models.md#videos-of-gltf) play by themselves.

## Playing, pausing and seeking

The methods [`clip:play`](../lua-api/video.md#clipplay) and [`clip:pause`](../lua-api/video.md#clippause) control the playback, and the properties `time`, `loop` and `speed` change it while it plays. Writing `time` seeks. A video that still loads starts once it is ready, so code can call `play` right after `load`. A seek shows the frame of the new time as soon as the decoder reaches it.

The video tells what happens through three events of [`clip:on`](../lua-api/video.md#cliponevent-fn-options): `ready`, `complete` and `error`. They reach Lua on the frame thread, so a listener may change scenes or the UI. A video that loops never reports `complete`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local video = require('haylen.video')

local Intro = {}

function Intro:finish()
    scene.replace(require('scenes.menu'))
end

function Intro:enter()
    self.clip = video.load('videos/intro.mp4', {autoplay = true, owner = self})
    self.clip:on('complete', function()
        self:finish()
    end, {owner = self})
end

function Intro:update(dt)
    if input.keyPressed('space') then
        self:finish()
    elseif input.keyPressed('right') then
        self.clip.time = self.clip.time + 10
    end
end

scene.push(Intro)
```

The `time` of a video follows the real clock, not the time scale of the app. A slow motion effect of the game therefore does not slow a cutscene down, while the `speed` of the video does, with its sound faster and higher or slower and lower. The time stops at the duration, where the video waits for its last frame before it ends. So `complete` comes after the last frame showed, even on a slow device.

The picture follows the sound. The sound plays on the clock of the audio output, which goes on while one frame of the app takes long, such as while a scene loads. The `time` of a video that plays its sound comes from the samples that the output took, so the picture skips ahead to its sound after such a frame. A video without sound, one whose sound ended before its picture and one whose sound the output does not play for a while, such as during a phone call, go on by the time of the frames. The `time` never goes back when the video changes between the two, and the sound starts again at the picture once the output returns.

## Following another clock

Sometimes the time of a video comes from somewhere else: a slider that a person drags, an animation that moves a door while a screen beside it plays, or a clock that several players share. Leave the video paused and call [`clip:follow`](../lua-api/video.md#clipfollowseconds) with that time in every frame. Small steps ahead play the frames in their order, and a jump seeks. A new jump waits until the picture of the one before it arrived, so the decoder never falls behind a slider that moves fast. The property `seeking` tells that a picture is still to come, for example to show a spinner over the video.

```lua
local ui = require('haylen.ui')
local video = require('haylen.video')

local clip = video.load('videos/engine-assembly.mp4', {muted = true})
clip:on('ready', function()
    ui.addImage('@assembly', clip.texture)
    ui.mount(ui.column{gap = 12,
        ui.image{image = '@assembly', aspectRatio = 16 / 9},
        ui.slider{value = 0, min = 0, max = clip.duration, onChange = function(event)
            clip:follow(event.value)
        end},
    })
end)
```

## Sound

The sound of a video plays on the `music` bus unless the option `bus` names another one, such as a bus for cutscenes or for ambience. Its `volume` and `muted` change while it plays. A video used as a silent background should start with `muted` set, so it never plays a moment of sound. The [buses](../audio/audio.md#buses) section of the audio guide explains how buses mix and how the settings of a game control them.

On the web, a browser may refuse sound until the person interacted with the page. A video then plays muted until the first tap, click or key, and its picture is not held back.

## Pause, owners and the end of a video

A video follows the pause of the game through its process mode, like the voices of the audio module. With the default mode, the pause holds the picture and the sound together. A menu background that must keep moving while the game is paused takes the mode `'always'`. The [pause and process modes](../core/lifecycle.md#pause-and-process-modes) section explains every mode.

Every video has an owner, like timers and listeners. It plays until its owner ends, such as the scene that loaded it, or until [`clip:release`](../lua-api/video.md#cliprelease) stops it. A release ends the decoder and the sound at once and keeps the last picture in the texture, which suits a cutscene that ends on a still frame while the next scene fades in.

```lua
local scene = require('haylen.scene')
local video = require('haylen.video')

local Menu = {}

function Menu:enter()
    self.background = video.load('videos/menu-loop.mp4', {
        autoplay = true,
        loop = true,
        muted = true,
        processMode = 'always',
        owner = self,
    })
end

scene.push(Menu)
```

## Formats and platforms

A video plays the formats that its platform plays. The [platforms](../lua-api/video.md#platforms) section of the reference lists the decoder of each platform and what it reads. The format that every decoder of that table reads is H.264 in an MP4 file with AAC sound. Use it unless a platform needs something else, and keep the size of the picture to what the screen shows, since a smaller file decodes with less work and downloads faster.

Android 8.1 lacks the media data source that the engine reads files through, and a Linux system plays videos only where it has GStreamer with the plugins of their format. There, and wherever a file does not decode, the video reports `error`. The code `unsupported` means the platform plays no video at all, and `failed` means this file did not play. An app that shows video on every platform plans for both: it skips an intro, or shows a still image of the clip instead.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local video = require('haylen.video')

local Trailer = {}

function Trailer:enter()
    self.clip = video.load('videos/trailer.mp4', {autoplay = true, loop = true, owner = self})
    self.clip:on('error', function(error)
        print('The trailer does not play: ' .. error.message)
        self.still = assets.texture('images/trailer-still.png')
    end, {owner = self})
end

function Trailer:render()
    graphics2d.beginScreen()
    local picture = self.still or self.clip.texture
    graphics2d.draw(picture, 0, 0, {width = 640, height = 360, pivotX = 0, pivotY = 0})
end

scene.push(Trailer)
```

## Performance

The frame thread does little for a video: it picks a frame and uploads it to the texture, once per frame at most, and the renderer keeps the memory of that upload so a video that changes every frame allocates nothing. The heavy work runs on the pools, and the media framework of the platform decodes on the video hardware of the device where it has one. So the cost that the app controls is the size of the picture, since each upload copies every pixel of it, and the number of videos that play at once. Pause or release a video that nobody sees, such as a monitor of a level that the camera left.

## From a plugin

A plugin of any language plays the videos of the app through the service `haylen.graphics.Videos` of the [plugin contract](../tools/contract.md), whose C++ client is `graphics::VideosClient`. The function `open` takes the path of the asset, how the video plays and a listener that hears `ready`, `complete` and `failed`, and returns a handle for `play`, `pause`, `setTime`, `follow`, `setPlayback`, `getState` and `close`. The volume and the speed count as they are, so a volume of 0 is silence and a speed of 0 is refused, and a caller in C fills both with 1 for a video that plays as its file has it. In C++, `graphics::VideoValues::makeOptions` and `makePlayback` fill the defaults of `Video::Options`. The video closes with its owner. The file opens through the same decoders as every video, so a format that a plugin adds plays here too.

The function `getTexture` returns the picture as a handle of `haylen.graphics.Textures`, which stays the same for the life of the video. A draw list draws it, and `getInstance` of that service hands it to a script as a texture of `haylen.graphics`.

```cpp
using haylen::graphics::VideosClient;

void Billboard::open() {
    videos = engine.getClient<VideosClient>();
    VideosClient::Options options = haylen::graphics::VideoValues::makeOptions();
    options.playback.muted = true;
    options.playback.loop = true;
    options.autoplay = true;
    clip = videos.open("videos/spot.mp4", options, haylen::core::ContractCallback::make<VideosClient::Event>([this](const VideosClient::Event& event) { hear(event); }), owner);
    picture = videos.getTexture(clip, owner);
}
```

## From C++

A video in C++ is a `graphics::Video`, which plays into its texture. The asset `video` of the graphics plugin hands out the `std::shared_ptr<graphics::VideoFile>` of a file, and the `video` plugin creates a video with `VideoPlugin::create`, from a file that the assets loaded or from a path whose asset it loads in the background. The plugin lends the file to the decoders of `haylen.graphics.VideoDecoders` on a worker of the I/O pool, keeps each video current at the start of every frame, opens the videos of a file again with `Video::reopen` when the assets report `AssetReloaded` for it, and stops a video with `VideoPlugin::release`. The signals `ready`, `completed` and `failed`, which hands over the `core::Failure`, of a video run on the frame thread.

```cpp
const auto file = engine.getAssets().load<std::shared_ptr<haylen::graphics::VideoFile>>("video", "videos/intro.mp4");
std::shared_ptr<haylen::graphics::Video> video = engine.getService<haylen::graphics::VideoPlugin>().create(engine, file, {.autoplay = true});
const haylen::core::Connection completed = video->completed.connect([] { haylen::core::Log::info("The intro video ended."); });
```

The decoders of video files are the registry `haylen.graphics.VideoDecoders` of the plugin contract, which the `video` plugin provides. Its `open` takes the `haylen.io.PackageReader` of the file and returns a `haylen.platform.VideoReader`, which hands over its frames as RGBA8 pixels, its sound as interleaved samples and, for a reader with a clock of its own, its time. A reader either decodes ahead of the playback on the task pool, or keeps a clock of its own and plays by itself, as the video element of a browser does. A file opens through the decoder of a plugin that recognizes its first bytes, and every other file opens through the decoders of the platform, the service `haylen.platform.SystemVideoDecoders`, which the runtime of the platform provides, as [the services of a port](../platform/ports.md#the-services-of-a-port) describe, and which fails with `failed` for a file that the platform cannot decode. A platform without that service, such as the headless platform, fails with the code `unsupported` every video that no decoder of a plugin opens.

### Video formats of plugins

A plugin adds a video format, such as a container or a codec that the platform lacks, or decodes a format of the platform in its own way, with a decoder. The decoders find the decoder of a file by its first bytes, never by its name, and a decoder that a plugin adds answers before the decoders of the platform, the one added last first, until its owner ends. A decoder implements the interface `haylen.graphics.VideoDecoder`, whose provider in C++ is `haylen::graphics::VideoDecoderProvider`:

- The function `listExtensions` writes the extensions of the files of the format, such as `.mkv`, each with its dot.
- The function `recognizes` reads the first bytes of the file that it borrows for the call and tells whether the file belongs to the format.
- The function `open` takes the file, reads its header on a worker of the I/O pool and returns the `haylen.platform.VideoReader` of the file, which reads the file in ranges and releases it with itself. Worker threads call the decoder, so it keeps no state of a file.

The method `assets::Manager::addExtensions` makes the files of its extensions load as `video` when a load names no type, which [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) does from Lua.

<!-- example
#include "haylen/graphics/VideoDecoderProvider.hpp"
extern haylen::graphics::VideoDecoderProvider& matroska;
extern HaylenHandle added;
extern HaylenOwner owner;
struct MatroskaPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VideoDecodersClient.hpp"

void MatroskaPlugin::start(haylen::core::Engine& engine) {
    const auto decoders = engine.getClient<haylen::graphics::VideoDecodersClient>();
    added = decoders.add(matroska.getClient(), owner);
    engine.getAssets().addExtensions("video", {".mkv"}, getLifetime());
}
```
