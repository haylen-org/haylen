# 🔊 Audio

This guide explains how a Haylen app plays sound. It covers sounds and how they load, voices, buses, music, the game pause, effects, loudness, positional audio and the acoustics of places. It also shows how an app records its own mix and how each platform shares the speaker with the system and with other apps. Read it before you add sound effects, music or a volume screen to an app. The [`haylen.audio` reference](../lua-api/audio.md) lists every function, option and error.

Haylen mixes sound with the [miniaudio](https://miniaud.io) library. Every audio call runs on the frame thread and returns at once. The mixing itself runs on the audio thread of the platform, which Lua code never touches. When the app has [no audio output](#without-an-audio-output), the mixing runs on the frame thread instead. The [architecture guide](../core/architecture.md) describes the threads.

## How the pieces fit

Six ideas make up the audio of an app.

- A **sound** is the audio data of a file, such as `jump.wav`. Load it once and play it many times.
- A **voice** is one playback of a sound. It has its own volume, pitch, pan, place and cursor, the point in the sound where it plays.
- A **bus** is a group of voices, such as all the music or all the interface sounds. A volume slider of a settings screen sets the volume of a bus.
- An **effect** changes the sound of a bus or of a voice, such as a filter, an echo or a room.
- The **listener** is the point in the world that hears. Positional voices fade and pan by their distance to it.
- The **output** is the audio device of the platform, which plays the mix.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

-- One sound, two voices on the bus "sfx", and a room effect on the whole bus.
local hit = assets.load('sfx/hit.wav')
audio.play(hit)
audio.play(hit, {volume = 0.5, pitch = 1.3})
audio.addBusEffect('sfx', audio.newEffect('reverb', {roomSize = 0.4, wet = 0.2}))
```

## Sounds

Sounds are assets of the type `sound` of [`haylen.assets`](../lua-api/assets.md). They load from WAV, Ogg Vorbis, MP3 and FLAC files, and from the files of every format that a [decoder of a plugin](#sound-formats-of-plugins) reads. An app holds a sound in one of two ways.

| Way | How to load | Memory | Use it for |
| --- | --- | --- | --- |
| Decoded | `assets.load('audio/ui/click.ogg')` | The whole sound, as 32-bit float samples. | Short effects that play often. A new voice reads samples that are already in memory. |
| Streamed | `assets.load('audio/music/day.mp3', 'sound', {stream = true})` | A reader of the encoded file, and for each voice a window of encoded bytes and about one second of decoded sound. | Music and long ambience of any length, which would take a lot of memory decoded. |

A decoded sound decodes when its asset loads. It decodes on worker threads when it loads through `assets.loadAsync` or a preload group. A streamed sound reads only the header of its file when it loads. The entries of a preload group take the same options, so a group can preload music as a stream.

```json
{
    "groups": {
        "gameplay": [
            "audio/effects/",
            "audio/ambient/fire-loop.ogg",
            {"path": "audio/music/day.mp3", "options": {"stream": true}}
        ]
    }
}
```

A loaded sound is a [`Sound`](../lua-api/audio.md#sound) value, which tells its length, channels and sample rate. Two handles of the same loaded sound compare equal with `==`.

### Streamed sounds

A streamed sound never holds its whole file. It keeps a reader of the package, which reads the file in ranges. Every voice of the sound decodes the file on its own as it plays, so a track of any length plays in the same small memory.

1. Each voice reads the encoded file through a window of 64 KiB.
2. The I/O pool, a set of worker threads for slow input and output, decodes that window into a ring of about one second of sound ahead of the cursor.
3. Once per frame, the mixer asks the I/O pool to fill every ring that has room.
4. The audio thread only takes sound from the ring. It never reads the package, decrypts or waits.

When a ring runs dry, the voice plays silence until the sound arrives. That happens only when the frame thread stalls for longer than the ring lasts. A voice that seeks plays silence until the I/O pool decoded the sound at the new cursor. A looping voice goes from the end of the file to its start without a gap, because the ring already holds the start when the end plays.

Folders, zip archives and protected releases all stream. A protected release decrypts and decompresses only the chunks around the cursor of a voice, one at a time. So a streamed track never exists decrypted as a whole, in memory or on disk. A read that fails, such as a damaged chunk of a release, ends the voice and reports an engine error.

Every format streams, with two differences in MP3 files:

- MP3 encoders usually write a Xing or Info header with the length of the file. An MP3 file without one is read through once when the sound loads, since only its frames tell its length.
- MP3 seeks by decoding forward, and a seek back decodes again from the start of the file. So a voice of a long MP3 track that often seeks back reads more of the file than a voice of the other formats.

### Seeking in streamed sounds

A voice of a streamed sound seeks when the app moves its cursor, when it starts partway with `startAt` and each time it goes back to the start of its loop. WAV files seek straight to the frame, and FLAC files find it through their seek table or by halving the file.

An Ogg Vorbis file is a chain of pages of a few KiB. The header of each page tells how many frames the file holds up to the end of that page. Each voice keeps an index of these pages, about 16 bytes per page, which is a few KiB for each minute of music.

1. While the voice plays, it records every page it reads.
2. A seek to a part that the voice never read halves that part of the file a few times, reading one page each time, until it finds a page close to the frame. Then it reads the page headers from there.
3. Decoding starts at the last page that ends a little before the frame. Vorbis needs one packet of sound before the frame to decode it, so the page ends at least that early.
4. The voice decodes forward only from that page and drops the frames before the frame it seeks to.

So a seek reads only a few pages, anywhere in a track of any length, and it is exact. The frames after it are the same frames, bit for bit, that a decoding from the start of the file gives. A long track can seek back and forth as often as a player drags its progress bar.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local album = assets.load('music/album-03.ogg', 'sound', {stream = true})
local track = audio.playMusic(album)
track.cursor = album.duration - 20
track.cursor = 30
```

### Remote sounds

A remote sound streams from a server, such as a podcast, the tracks of a music service or a radio station. The function [`audio.openStreamAsync(address, options)`](../lua-api/audio.md#audioopenstreamasyncaddress-options) opens an `http` or `https` address and resolves with a streamed [`Sound`](../lua-api/audio.md#sound) that plays like any other one. It reads the WAV, Ogg Vorbis, MP3 and FLAC files that the decoders of the engine and of plugins read.

```lua
local async = require('async')
local audio = require('haylen.audio')
local events = require('haylen.events')

events.on('audioBuffering', function(event)
    print(event.voice, event.buffering and 'Waiting for the network.' or 'Playing.')
end)

async.spawn(function()
    local episode = audio.openStreamAsync('https://example.com/podcast/episode-12.mp3', {readAhead = 20}):await()
    local voice = audio.playMusic(episode)
    voice.cursor = 600
end)
```

The bytes travel in blocks of 64 KiB, and each block that arrived waits in a cache file in the storage of the app, which never grows past `cacheSize`. A voice decodes a block only once it arrived, so the workers of the I/O pool never wait for the network. While the bytes that a voice reads next travel, the voice plays silence, and the event `audioBuffering` tells the app that it waits and then that it plays again, so a player shows a spinner. The read-ahead keeps the seconds of `readAhead` past the cursor of every voice on their way, from the bitrate of the file.

How the sound behaves depends on what the server answers:

- A server that answers ranges, as file servers and every common content delivery network do, gives a sound that seeks anywhere. A seek inside the cache plays at once, and a seek outside it asks the server only for the blocks it needs, so a long episode never downloads whole.
- A server that answers ranges with the whole file still plays, as long as the file fits the cache, since the file then arrives once from its start and seeks inside the cache. A larger file rejects the promise with a sentence that says to raise the cache or to serve ranges.
- A live source tells no length, such as a radio station. It becomes a sound whose `seekable` is `false`, with a `frameCount` of `0`, whose voices play forward from where the source is and take no cursor, no `startAt` and no loop region. Each voice opens a connection of its own, and a voice that loops opens the source again when it ends.

A range that fails, or whose server sends nothing for `timeout` seconds, is asked for again after a pause that grows from a quarter of a second to four seconds, so a voice waits through a network that drops, such as a phone in a tunnel, and plays on once it returns. A file that changed on its server while it plays, and a whole file whose connection ends early, fail the voice that reads it, which reports an engine error. The files of the network open only from a worker, so a load of an `http` or `https` address on the frame thread fails with a sentence that names the asynchronous function, and `assets.loadAsync` loads any asset, such as a picture, from an address the same way.

A page plays remote sounds the same way. Its blocks arrive through `fetch` with the header `Range`, and its cache lives in the database of the page that keeps the user data of its `storageNamespace`, so two projects of a web editor never share one. A page runs every job on its one thread, so no read there waits for its bytes. A read of bytes that have not arrived stops at once, and the work runs again once they arrived: the opening of a sound, and a voice that seeks to bytes the cache lacks, which opens its stream again and moves to its cursor. An MP3 file without a table of its frames seeks by decoding from its start, so on a page such a seek waits until every byte up to the cursor arrived. A server of another origin than the page must allow the page through CORS and expose the header `Content-Range` with `Access-Control-Expose-Headers`, without which the page cannot read the size of the file. An asynchronous load of an `http` or `https` address, such as `assets.loadAsync` or a preload group, works on a page as well, since it opens the file again until its server answered and reads on from where it stopped once more bytes arrived, while a load that returns the asset at once fails there with a sentence that names `loadAsync`.

Some audio stays with the media player of the platform, which a plugin brings: AAC in MP4 files, streams of HLS and DASH, and media protected by digital rights management, whose keys only the player of the system holds.

A remote sound plays on in the background like every sound, in an app that declares that it plays there, as [playing in the background](#playing-in-the-background) describes. The voice goes on when the window of the app goes away, such as the scene of an iPhone that the person closed while a station plays.

### Sounds made at run time

A sound can also come from bytes in memory, such as a recording that a plugin returns, or audio that the app downloaded or made itself. The function [`audio.newSound(bytes, options)`](../lua-api/audio.md#audionewsoundbytes-options) decodes the bytes of a WAV, Ogg Vorbis, MP3 or FLAC file, or streams them with `stream = true`. It also takes raw samples, as 32-bit floats or 16-bit integers, with their sample rate and channels.

```lua
local audio = require('haylen.audio')

-- Half a second of a falling tone, made in Lua as 32-bit float samples.
local rate, samples = 44100, {}
for index = 1, rate // 2 do
    local frequency = 880 - index / rate * 800
    samples[index] = string.pack('<f', math.sin(index * 2 * math.pi * frequency / rate) * 0.3)
end
audio.play(audio.newSound(table.concat(samples), {format = 'float32', sampleRate = rate, channels = 1}))
```

### Audio streams

An audio stream plays samples that arrive while it plays. The app makes one with [`audio.newStream`](../lua-api/audio.md#audionewstreamoptions) and fills it itself, such as a synthesizer, a tracker or audio that the app decodes. A plugin can also feed one, which its native part fills from a microphone, a speech synthesizer or a radio of the network. The stream works like this:

- The producer pushes samples into a lock-free ring of the stream, in its own sample rate and channels. A script pushes the samples of a frame in one call of `stream:push`, from a float buffer or a data view, never one call for each sample. Native code pushes from any thread, one thread at a time, in floats or 16-bit integers.
- The voice reads the ring on the audio thread. It turns the samples into floats, resamples them to the rate of the mixer and spreads them over its channels.
- A voice that finds fewer samples than it needs plays silence for the rest and counts an underrun. It never ends by itself.
- The voice takes the options of `audio.play` that make sense for a live stream. So it plays through a bus, follows the pause through its process mode, takes effects and can be positional. A loop, a start time and a pitch variation mean nothing for it.
- The ring has one reader, so a new voice of a stream takes it over from the voice that played it before. It has one producer too, so a script pushes only into the streams it made.
- The app can also read the newest samples into a float buffer, such as for a level meter.

A script keeps the ring ahead of the voice by filling, in every frame, the room that the voice made: `capacity - buffered` frames. The ring is the latency of the stream, so a capacity of a tenth of a second plays a change of the synthesizer within that time and survives a frame that comes that late.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')

local scene = require('haylen.scene')

local stream = audio.newStream({sampleRate = 48000, capacity = 4800})
local block = collections.newFloatBuffer(stream.capacity)
local phase = 0

scene.push({
    enter = function(self)
        self.voice = stream:play({bus = 'sfx'})
    end,
    update = function(self, dt)
        -- Fills the room in the ring with a square wave of 220 hertz.
        local frames = stream.capacity - stream.buffered
        for index = 1, frames do
            block[index] = phase < 0.5 and 0.2 or -0.2
            phase = (phase + 220 / stream.sampleRate) % 1
        end
        stream:push(block, frames)
    end,
})
```

The [`haylen.audio` reference](../lua-api/audio.md#audiostream) describes the Lua side, and the [plugin guide](../platform/plugins.md#streams) shows how native code pushes samples.

### Sound formats of plugins

The engine reads every sound file through the decoders of the audio plugin, the class `haylen::audio::Decoders` of `haylen/audio/Decoders.hpp`, which C++ finds as the service `haylen.audio.SoundDecoders` and plugins of any language reach as the registry `haylen.audio.Decoders` of the contract. The [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) `haylen.audio.vorbis` and `haylen.audio.miniaudio` add the decoders of the engine, one of Ogg Vorbis and one of WAV, FLAC and MP3, so an app whose sounds are all of a format of a plugin removes them in `engine.remove` and ships without their code. A decoder picks the files it reads by their first bytes, never by their names, so a file with the wrong extension still plays.

A C++ plugin adds a format, such as Opus, or reads a format of the engine in its own way, with a `haylen::audio::Decoder` of `haylen/audio/Decoder.hpp`:

- The method `getExtensions` names the extensions of the files of the format, such as `.opus`.
- The method `recognizes` reads the first bytes of a file through its `io::PackageReader` and tells whether the file belongs to the format.
- The method `open` opens a file and returns a `Decoder::Stream`, which tells the channels, the sample rate and the length of the file, decodes frames as 32-bit floats and seeks to a frame. It reads the file in ranges, so the same stream serves decoded sounds and streamed ones. Worker threads call it, so a decoder keeps no state of a file outside its streams.

The method `Decoders::add` adds the decoder with an owner, and the decoder answers before the decoders of the engine until its owner ends. The method `assets::Manager::addExtensions` makes the files of its extensions load as the type `sound` when a load names no type, which [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) does from Lua.

```cpp
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/Engine.hpp"

void OpusPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::audio::Decoders>().add(std::make_shared<OpusDecoder>(), getLifetime());
    engine.getAssets().addExtensions("sound", {".opus"}, getLifetime());
}
```

### The mixer for plugins of any language

The audio plugin provides the mixer and the decoders to plugins of any language through the [plugin contract](../tools/contract.md), whose description is `engine/contract/audio.json`. The service `haylen.audio.Mixer` does everything that the C++ mixer does: it plays sounds and music, changes voices, buses, limits, the listener and the spatialization, adds effects, puts a spatializer and a head for binaural sound in place, reads the route, the format and the state of the output and opens taps of the mix. The registry `haylen.audio.Decoders` adds the decoders of plugins under an owner and opens files through every decoder. The mixer plays through the audio that the app chose, so an app that replaces the audio of the engine keeps plugins playing through its mixer.

A plugin of any language hands the mixer objects of its own:

- A `haylen.audio.Sound` tells its format and opens a `haylen.audio.SoundStream`, which fills a data view with frames of 32-bit floats and seeks to a frame. The mixer plays it as a [streamed sound](#streamed-sounds), so worker threads read its streams ahead of the playback. The mixer keeps one sound of the engine for each object, so a limit, a second play and a removal find it again.
- A `haylen.audio.Effect` prepares for the format of the mix and processes blocks of at most 1024 frames on the audio thread. A block that it answers with another size plays as silence, and the frame thread reports it as an error of the engine.
- A `haylen.audio.Spatializer` gives each positional voice its gain, pan, pitch and filter. It lasts until its owner ends, and the voices then go back to the spatializer of the engine.
- A `haylen.audio.Decoder` names its extensions, recognizes its files by their first bytes and opens them as streams.
- A live `haylen.audio.SoundStream`, such as the voice of a call or the output of a synthesizer, plays through `playStream`. A live stream never ends by itself and never seeks. A read that returns fewer frames than it was asked for means that the rest has not arrived yet, so the voice plays silence and reads again. The mixer moves what the stream holds into memory that the audio thread reads in every frame, about a fifth of a second ahead, and releases the stream once its voice ends.

The sounds, the audio streams and the effects that the engine lends, such as the ones that a script holds, come back to the mixer as they are, so they cross the contract without a copy. The C++ layer of the contract wraps every object, so a C++ plugin reaches the mixer through `haylen::audio::MixerClient`, which `engine.findClient` returns and which is not present in an app without audio:

```cpp
#include "haylen/audio/LiveStream.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/core/Engine.hpp"

// Plays the synthesizer of the plugin, a "haylen::audio::SoundProvider", and a recorded sound of the engine on the bus "sfx", and the samples that a call pushes into an audio stream on the bus "ambience".
void SynthPlugin::play(haylen::core::Engine& engine) {
    const auto mixer = engine.findClient<haylen::audio::MixerClient>();
    if (!mixer.isPresent()) {
        return;
    }

    const haylen::audio::MixerClient::PlayOptions options = haylen::audio::MixerValues::makePlayOptions(mixer.findBus("sfx"));
    voice = mixer.play(synth.getClient(), options);

    const haylen::audio::SoundObject chime(chimeSound);
    static_cast<void>(mixer.play(chime.getClient(), options));

    const haylen::audio::MixerClient::PlayOptions callOptions = haylen::audio::MixerValues::makePlayOptions(mixer.findBus("ambience"));
    callVoice = mixer.playStream(haylen::audio::LiveStream::lend(callStream), callOptions);
}
```

The options of the contract are plain structs, so a plugin fills every value it needs, such as the volume and the pitch, which play nothing at 0. The function `MixerValues::makePlayOptions` fills them with the defaults of the C++ mixer for a bus, and `MixerValues::findBus` answers nothing for a name without a bus, where `findBus` of the client fails with `notFound`. A `SoundObject` lends a `haylen::audio::Sound` to the mixer while it lives, an `EffectObject` lends a `std::shared_ptr<haylen::audio::Effect>`, whose `take` hands the lent object to a call that keeps the effect, such as `addEffect`, and `LiveStream::lend` lends a `std::shared_ptr<haylen::platform::AudioStream>`, which plays as it is. The functions `SoundObject::find` and `EffectObject::find` give back the sound or the effect of the engine behind an object that the mixer hands out, such as the music that `getMusic` returns or the effects that `listEffects` and `listBusEffects` write, and a `HrtfSet` keeps the `.hrtf` file of its responses in `getFile`, which `setHrtfSet` takes and `getHrtfSet` answers. The parts of the engine outside the audio play through the client the same way: the listeners and the sounds of nodes, the 3D sound occlusion, the sound of videos, the sounds of the UI and the statistics of the debug tools, so they follow a mixer that a plugin provides. A bus is the handle that `createBus` or `findBus` returns, and a voice is the same number that `haylen.audio` gives scripts. Everything that `haylen.audio` does with the mixer goes through `haylen.audio.Mixer` too: the plays, the voices, the buses and their effects, the listener, the spatialization, the head, the taps, the zones and the state of the output, so a plugin that provides the mixer hears every call of a script and answers every question.

## Voices

The function [`audio.play(sound, options)`](../lua-api/audio.md#audioplaysound-options) starts a voice and returns its [`Voice`](../lua-api/audio.md#voice). Keep the voice to change or stop it later through its properties and methods. Options set the bus, volume, pitch, pan, loop, fade in, start time, place, process mode, effects and priority of the voice.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local crackle = audio.play(assets.load('audio/ambient/fire-loop.ogg'), {bus = 'ambience', loop = true, fadeIn = 1, volume = 0.7})
crackle.volume = 0.4
crackle:stop({fadeOut = 0.5})
```

These rules make voices safe to use from any code:

- A [`Voice`](../lua-api/audio.md#voice) stays safe after the voice ends. Its calls then do nothing, and its `active` reads `false`. So code never has to check a voice before it stops it.
- A paused voice keeps its cursor and still counts as active. A stopped voice stops counting as active at once, even while it fades out.
- Volumes, pitches, pans and places must be finite numbers, and pitches must be above `0`. So a stray `0 / 0` raises an error at once, instead of silencing a bus and its effects for good.
- The engine releases the voices that ended once per frame. Until then, `audio.voiceCount()` still counts them.
- Every stop, pause and steal fades over at least 5 milliseconds, the constant `Mixer::kDeclickSeconds`. Cutting a sound in the middle of a wave would click. A voice that resumes fades in over the same short ramp.

### Pitch variation

A sound that repeats, such as footsteps, hits and clicks, sounds mechanical when every play is the same. The option `pitchVariation` picks a new pitch for each play, at random around `pitch`. The property `pitch` of the voice returns the pitch that was picked. The function `audio.seedVariation(seed)` makes the picks repeat for the same seed, which replays and tests need.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local step = assets.load('audio/effects/footstep-1.ogg')
audio.play(step, {volume = 0.35, pitchVariation = 0.08})
```

### Too many voices

At most 128 voices play at once. When every voice is busy, a new voice stops a voice that is not music. It picks the voice with the lowest `priority`, then the quietest of those, then the oldest. Give dialogue and interface sounds a high priority, so they outlast the sounds that matter less.

A sound that many objects trigger in the same frame, such as fifty coins at once, would stack into one loud blast. The function [`audio.setLimit(sound, limit)`](../lua-api/audio.md#audiosetlimitsound-limit) bounds one sound: how many of its voices play at once, the time between two of its plays, and which voice a new play replaces.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local coin = assets.load('sfx/coin.wav')
audio.setLimit(coin, {voices = 4, cooldown = 0.03, steal = 'quietest'})
local line = audio.play(assets.load('voice/line-01.ogg'), {priority = 220})
print(line.active)
```

## Buses

Every voice plays through a bus, and buses form a tree. The root bus, `master`, feeds the output. The buses `music`, `sfx`, `ui` and `ambience` exist from the start as children of `master`. A voice plays on `sfx` and music plays on `music`, unless the options name another bus.

```text
master
├── ambience
├── music
├── sfx
└── ui
```

The volume of a voice is multiplied by the volume of its bus and of every bus above it. So one call changes a whole group of sounds, which is what a volume slider needs. A bus also has a mute that keeps its volume, a [process mode](#pause-and-process-modes) that its voices inherit, and a chain of [effects](#effects) that processes everything it mixes. Add buses of your own with `audio.addBus(name, parent)`, such as `footsteps` under `sfx` or `voices` under `master`. The [reference](../lua-api/audio.md#buses) lists every bus function.

```lua
local audio = require('haylen.audio')

audio.addBus('footsteps', 'sfx')
audio.setBusVolume('music', 0.5)
audio.setBusMuted('ui', true)

-- Fades the whole mix out over a second and a half.
audio.setBusVolume('master', 0, 1.5)
```

The module [`haylen.preferences`](../lua-api/preferences.md) saves the volume and the mute of every bus. The function `preferences.capture()` stores them in the groups `audio.volume` and `audio.muted`, under the name of each bus, such as `audio.volume.music`. A bus whose name holds a dot keeps its own entry in the group too. The function `preferences.apply()` restores them, and it skips the buses that do not exist yet. So create your own buses before you call `preferences.apply()`.

```lua
local audio = require('haylen.audio')
local preferences = require('haylen.preferences')

audio.addBus('voices')
preferences.apply()
```

## Music

Music plays one track at a time on a voice of its own. The function [`audio.playMusic(sound, options)`](../lua-api/audio.md#audioplaymusicsound-options) starts a track and crossfades from the track before over `fade` seconds, `1` by default: the old track fades out while the new one fades in. Music loops unless `loop = false`, and it plays on the `music` bus unless `bus` names another. Load long tracks as streams.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local calm = assets.load('music/calm.ogg', 'sound', {stream = true})
local battle = assets.load('music/battle.ogg', 'sound', {stream = true})

audio.playMusic(calm, {volume = 0.8})
local music = audio.playMusic(battle, {fade = 2})

-- Only the music pauses, while the effects and the interface sounds keep playing.
music:pause()
music:resume()
```

- The function `audio.playMusic` returns the `Voice` of the track, which controls it like any voice. So `music:pause()` and `music:resume()` pause the music alone, and its `volume`, `music:addEffect` and `music:stop` reach the track.
- A call for the track that already plays keeps it going on the same voice, paused or not, and only changes its volume. So a scene can call `playMusic` in its `enter` hook, and the music never restarts when the player comes back to the scene.
- A paused track that the next one replaces stops without sounding again, and the next track plays.
- A track that cannot play raises an error and leaves the current track playing.
- The function `audio.stopMusic(fadeOut)` fades the track out over 1 second by default, and `audio.stopMusic(0)` stops it at once.
- The function `audio.music()` returns the sound that plays or is paused, or `nil`. A track stopped through its voice counts as over.
- The music voice is the last one that the voice limit stops.

### Intro loops

Many tracks start with an intro and then repeat a loop. Keep both in one file and give the loop points in seconds with `loopStart` and `loopEnd`. The voice plays from its start to `loopEnd` once, then repeats from `loopStart`. The jump is exact to the sample, without a gap, also for streamed tracks, which decode the start of the loop right after its end. Ogg Vorbis and WAV loop without a seam. MP3 encoders pad the start and the end of a file, and the decoder cannot always trim that padding. So use the other formats for loops that must be seamless.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local battle = assets.load('music/battle.ogg', 'sound', {stream = true})
audio.playMusic(battle, {loopStart = 8.0, loopEnd = 72.0})
```

## Pause and process modes

The game pause of `haylen.setPaused` reaches sounds through process modes, the same modes that scenes, timers and tweens use, as the [lifecycle guide](../core/lifecycle.md#pause-and-process-modes) explains. A voice plays only while its process mode runs in the current pause state. A voice that the pause stops keeps its cursor and still counts as active. It plays on from where it stopped when the pause ends.

Every bus has a process mode that its voices inherit. A bus in `'inherit'` takes the mode of its parent, and `master` counts `'inherit'` as `'pausable'`. The buses start with the modes most games want: effects and ambience stop with the game, while music and interface sounds keep playing. So a pause menu keeps its music and its clicks.

| Bus | Mode |
| --- | --- |
| `master` | `'inherit'`, which counts as `'pausable'` |
| `music` | `'always'` |
| `ui` | `'always'` |
| `sfx` | `'pausable'` |
| `ambience` | `'pausable'` |
| Buses of the app | `'inherit'`, the mode of their parent |

Change the mode of a bus with `audio.setBusProcessMode(bus, mode)`, or give one voice a mode of its own with the option `processMode` of `audio.play`. A countdown that must keep ticking through the pause plays as `'always'`. The music of a pause menu plays as `'whenPaused'`. A game whose music should stop with it moves the `music` bus to `'pausable'`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local haylen = require('haylen')

audio.setBusProcessMode('music', 'pausable')
audio.playMusic(assets.load('music/level.ogg', 'sound', {stream = true}))
audio.play(assets.load('sfx/fuse.wav'), {loop = true, processMode = 'always'})
local menuMusic = audio.play(assets.load('music/pause.ogg'), {bus = 'music', loop = true, processMode = 'whenPaused'})

-- The level music and the effects stop, the fuse keeps burning and the pause music starts.
haylen.setPaused(true)
print(menuMusic.processMode, audio.busProcessMode('sfx'))
```

Voices also pause for reasons of their own. Each reason holds a voice apart from the others, so the end of one pause never resumes a voice that another reason still holds.

- The call `voice:pause()` is the pause of one voice by the app, and `voice.paused` reads it.
- The function `audio.pauseAll()` pauses every voice that exists at that moment, such as while a cutscene or a dialog takes over. The function `audio.resumeAll()` resumes them. A voice that the app paused by itself stays paused, and voices that started in between play as usual.
- A system [interruption](#interruptions) pauses every voice for a reason of its own in the same way.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {bus = 'ambience', loop = true})
local rain = audio.play(assets.load('sfx/rain.ogg'), {bus = 'ambience', loop = true})
radio:pause()

audio.pauseAll()
audio.play(assets.load('sfx/dialog-open.wav'), {bus = 'ui'})
audio.resumeAll()

-- The rain plays again, and the radio that the player turned off stays off.
print(radio.paused, rain.paused)
```

The function `audio.busStats()` tells, for every bus, how many voices play through it and how many of them play or are paused. It also tells whether the mode of the bus runs in the current pause state. Use it in debug overlays and tests.

```lua
local audio = require('haylen.audio')

for _, bus in ipairs(audio.busStats()) do
    print(bus.name, bus.voices, bus.playing, bus.paused, bus.processing)
end
```

## Effects

Effects process sound inside the mixer. An effect on a bus processes everything the bus mixes. An effect on a voice processes that voice before its bus. The function [`audio.newEffect(kind, options)`](../lua-api/audio.md#audioneweffectkind-options) makes one, and the reference lists the parameters and defaults of each kind.

| Kind | What it does | Use it for |
| --- | --- | --- |
| `'lowpass'` | Removes the highs above the cutoff. | A sound behind a wall or underwater, or the game under a menu. |
| `'highpass'` | Removes the lows below the cutoff. | A radio, a phone or a thin intercom. |
| `'bandpass'` | Keeps a band around the cutoff, narrower as `q` grows. | A voice through a tin can. |
| `'notch'` | Removes a band around the cutoff. | A hum. |
| `'peak'` | Lifts or cuts a band around the cutoff by `gain` decibels. | One band of an equalizer. |
| `'lowShelf'`, `'highShelf'` | Lifts or cuts everything below or above the cutoff by `gain` decibels. | The bass and treble of an equalizer. |
| `'delay'` | Repeats the sound after `time` seconds, each repeat softer than the one before. | Echoes of a canyon, or a short slapback. |
| `'reverb'` | Places the sound in a space, from a small room to a large hall. | Caves, halls and corridors. |
| `'limiter'` | Keeps every sample under a level. | A bus that must never clip, as [loudness](#loudness-and-latency) explains. |
| `'compressor'` | Turns down what passes a threshold, by a ratio, with an attack and a release. | Voices that stay clear over music, and a mix that feels dense. |
| `'distortion'` | Bends the wave, softly or with hard clipping, after a drive. | An overdriven guitar, a broken radio or an engine under strain. |
| `'chorus'` | Adds three copies that drift in time and spread across the channels. | A wide pad, a choir or a dreamy flashback. |
| `'flanger'` | Adds one copy a few milliseconds late that sweeps, fed back into itself. | A jet, a teleporter or a psychedelic sweep. |
| `'gain'` | Sets a volume and a pan at one place of a chain. | Driving a distortion harder, or a sound that moves from side to side. |
| `'pitchShift'` | Moves the pitch by semitones and keeps the length. | Monster and chipmunk voices, or a bus that slows with the game. |
| `'bitcrusher'` | Keeps fewer levels in each sample and holds samples for several frames. | Retro consoles, a damaged robot or a glitch. |
| `'analyzer'` | Measures the spectrum and the waveform of the sound and lets it through as it is. | Visualizers, lights that pulse with the music and effects that react to the sound, as [measuring the sound](#measuring-the-sound) explains. |

The filters are the standard second-order filters of the Audio EQ Cookbook. The parameter `cutoff` is in hertz. The default `q` of `0.7071` gives the flattest response without a bump. The delay keeps up to `maxTime` seconds of sound, at most 10. The reverb follows the Freeverb design: comb filters in parallel and allpass filters in series.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

-- A cave, where every sound effect rings.
audio.addBusEffect('sfx', audio.newEffect('reverb', {roomSize = 0.85, damping = 0.3, wet = 0.4}))

-- One shout with an echo of its own.
local echo = audio.newEffect('delay', {time = 0.35, feedback = 0.45, wet = 0.6})
audio.play(assets.load('sfx/shout.wav'), {effects = {echo}})
```

- Effects of one bus or voice run in the order they were added. The function `audio.busEffects(bus)` and the property `effects` of a voice list them in that order.
- An effect processes one bus or one voice at a time. Adding it to a second one raises an error until it leaves the first. Put an effect that many sounds share on a bus, and give each voice that needs its own effect an effect of its own.
- A voice lets its echo and its reverb ring out after it ends, until they fall silent. Then the effect is free for another voice.

The compressor follows the loudest channel of each frame with a soft knee, as studio compressors do. The chorus and the flanger read a delay line that a slow sine wave moves, and the pitch shift crosses a window of the input with two read heads that fade into each other, so it changes the pitch without the speed.

### Chains described by data

A chain of effects can be a table of descriptions, such as the settings of a sound design that a file or a tool keeps. Each description names its `kind` and holds the options of that kind, and an optional `name` reaches its effect later. The function [`audio.newEffects`](../lua-api/audio.md#audioneweffectslist) makes the effects of a chain and returns them in order and by name, so tweens animate their parameters. A bus takes a whole chain in one call of `audio.addBusEffect`, and the `effects` option of `audio.play` takes a chain or descriptions as they are.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local tween = require('haylen.tween')

-- A boss whose voice drops and roughens as it weakens.
local voice = audio.newEffects({
    {kind = 'pitchShift', name = 'pitch', semitones = -3},
    {kind = 'distortion', name = 'grit', drive = 6, wet = 0.4, dry = 0.6},
    {kind = 'compressor', threshold = -20, ratio = 4, makeup = 3},
})
audio.play(assets.load('sfx/boss-laugh.wav'), {effects = voice})
tween.to(voice.pitch, 3, {semitones = -9})
tween.to(voice.grit, 3, {drive = 24})
```

### Changing effects while they play

The parameters of an effect are properties that change at any time, such as `muffle.cutoff = 400`. The audio thread uses a new value from the next block it mixes. Tweens animate these properties in C++, without running Lua on every frame.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')
local tween = require('haylen.tween')

-- The music keeps playing through the pause, and it grows muffled while the game is paused.
local muffle = audio.newEffect('lowpass', {cutoff = 20000})
audio.addBusEffect('music', muffle)

events.on('paused', function()
    tween.to(muffle, 0.3, {cutoff = 500}, {processMode = 'always'})
end)
events.on('unpaused', function()
    tween.to(muffle, 0.3, {cutoff = 20000}, {processMode = 'always'})
end)
```

Haylen writes its effects as nodes of its own in the node graph of miniaudio. The filter and delay nodes that miniaudio brings rewrite their numbers from the calling thread while the audio thread reads them. Their delay also cannot change its time. The effects of Haylen keep their parameters in atomic values, which the audio thread picks up safely on its next block. Their delay glides to a new time, which bends the pitch of its repeats like a tape delay instead of clicking.

## Loudness and latency

Many loud sounds at once add up past full scale and crackle. So the engine puts a [limiter](../lua-api/audio.md#limiter) on the `master` bus of every app. It keeps every sample under `0.9` and recovers over `0.1` seconds after a peak. Set the key `audio.limiter` of `haylen.json` to `false` to leave it out. The function `audio.newEffect('limiter', options)` makes more limiters for any bus or voice.

Latency is the time from a tap to its sound. The key `audio.latency` of `haylen.json` trades it for power with `'low'`, `'balanced'` or `'powerSaving'`, and `audio.outputLatency()` tells the seconds that the device buffers.

```json
{
    "name": "Drum Pad",
    "identifier": "com.haylen.app.drums",
    "audio": {"latency": "low", "limiter": true}
}
```

Browsers keep sound locked until the first tap, click or key on the page. Until then `audio.outputState()` returns `'locked'`, and the event `audioUnlocked` tells when the sound starts. A web app can show a hint to turn the sound on meanwhile.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

local hint = {visible = audio.outputState() == 'locked'}
events.on('audioUnlocked', function()
    hint.visible = false
end, {owner = hint})
```

## Speakers and channel layouts

The mix plays to a channel layout, the speakers of the output in the order of its channels. The layouts are `'mono'`, `'stereo'`, `'quad'` with a back pair, `'surround51'` with a center, a low-frequency channel and a side pair, and `'surround71'` with a back pair and a side pair. The key `audio.channels` of `haylen.json` picks one, and its default `'auto'` takes the layout that the output reports each time it opens, so a game on a television with 5.1 speakers plays in 5.1 and the same game on a phone plays in stereo.

```json
{
    "name": "Space Race",
    "identifier": "com.haylen.app.race",
    "audio": {"channels": "auto"}
}
```

The output converts the layout of the mix to the speakers it has. A mix in 5.1 on headphones mixes the center into both ears and the surrounds into their sides, so an app that names a layout still plays everywhere. A sound that is not placed plays its own channels on the front pair, a mono sound on both front speakers, and the low-frequency channel plays only what a voice sends to it with `lowFrequencySend`.

A positional voice on a layout of more than two channels plays from the two speakers around its direction, with the same loudness wherever it stands. A voice in the world spreads over every speaker as it comes within the pan distance or rises right above the listener, and a voice on the plane of a 2D scene stays between the front speakers. On stereo a positional voice pans as a balance, as the [positional audio](#positional-audio) section explains. The function [`audio.channelLayout`](../lua-api/audio.md#audiochannellayout) tells the speakers of the mix.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local blast = assets.load('sfx/blast.wav')
audio.play(blast, {position = {-6, 0, 4}, lowFrequencySend = 0.6})
print(audio.channelLayout().kind)
```

Each output reports its layout through the audio library of the engine.

| Output | Layout with `'auto'` |
| --- | --- |
| macOS | The channels of the Core Audio output. |
| iOS, iPadOS, tvOS, visionOS and Mac Catalyst | Every channel of the route of the audio session, up to the eight of 7.1, such as the 5.1 speakers of a television that an Apple TV plays to through HDMI. The session opens two channels unless the app asks for more, so the engine asks it for the channels of the route before it opens the output, or for the channels of the layout of the app where the route has them, and asks again when the route moves to other speakers. |
| Windows | The speaker setup of the output in the sound settings, through WASAPI. |
| Linux | The channels of the output of PulseAudio, which PipeWire serves too, or of ALSA. |
| Android | The channels of the AAudio stream, usually two. |
| Web | Every speaker of the page, which the destination of its audio context reports, rounded down to the largest layout that they play, up to the eight of 7.1. The page learns its speakers once the first output made its audio context, so that output plays stereo and the engine opens it again with every speaker, and the mix follows the speakers that the person plugs in. |
| Ports | The format that the playback of `haylen.audio.Output` reports for a request of `0` channels, which the output opens again once the channels of its route change. |

The mix takes the layout once the output opens, which happens on a thread of its own. Until then it mixes in stereo, and when the output opens with other speakers, or the route of the output moves to other speakers, the mix builds itself again in the new layout between two frames. Every voice goes on from its place with its effects, fades in progress land on their end, the tails of finished voices end, and the open [taps](../lua-api/audio.md#audiotapmasteroptions) close, since the mix no longer has their channels.

## Positional audio

A voice becomes positional when `audio.play` receives a place, or when the `position` or the `emitter` of the voice gives it one. The place of a voice, its emitter, lives in one of two spaces. The plane is the plane of a 2D scene, in the units of its world, where `x` and `y` place a voice. The world is the world of a 3D scene, in meters, where `position` places a voice. Each space keeps its own settings, so a 2D scene and a 3D scene that play at once each sound right. The listener is the point in the world that hears. It has a `position`, a `forward` and an `up` that give its right, along which voices pan, and a `velocity` that the Doppler effect reads, and it stays at the origin, facing `-z` with `+y` up, until `audio.setListener(listener)` places it. A 2D world keeps it at `z` 0 with those directions, so its right is `+x`. The engine updates every positional voice once per frame, after the scenes update. So it is enough to place the listener and move the voices in `update`. A listener that moves places every positional voice for its new place at once, so a listener that follows the head in [XR](../xr/xr.md#the-frame) hears from the pose that the runtime predicts for the frame.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local chop = assets.load('audio/effects/chop.ogg')
audio.setSpatialization({maxDistance = 1200, panDistance = 800, doppler = 1})

scene.push({
    enter = function(self)
        self.player = {x = 0, y = 0}
        self.camera = graphics2d.newCamera()
        self.rig = graphics2d.newCameraRig('follow', self.camera)
    end,
    update = function(self, dt)
        self.rig:update(self.player.x, self.player.y, dt)
        audio.setListener(self.camera:audioListener())
    end,
    chop = function(self, tree)
        audio.play(chop, {x = tree.x, y = tree.y, pitchVariation = 0.08})
    end,
})
```

The method `camera:audioListener()` of a 2D camera returns the listener that hears what its view shows: at its position plus its offset, without its shake. A listener that moves gives its `velocity` too, so the Doppler effect hears it move, while the engine measures the velocity of each voice from its movement between frames. A node of a [2D node tree](../2d/nodes.md#other-components) places the listener with a `listener2d` component instead, which follows the node with its turn and measures its velocity, so the app hears from where a character stands wherever the camera looks.

The place changes the volume, the pan, the pitch and the highs of a voice, so a positional sound stays a plain stereo sound. The highs above 5000 hertz fade through a high shelf of the voice, which the cone and the air of the world lower, and which a voice whose highs never fade never gets. When a game wants the muffling of walls, it adds a lowpass effect to the voice. The property `spatialMix` of a voice returns what the place did to it in the last frame, with the gain that each ear hears and the gain of its highs.

### Voices in a 3D world

A voice of a 3D scene takes its `position` in meters, and the listener usually follows the camera through `camera:audioListener()` of the 3D camera, which stands at the camera and faces where it looks. The world fades with the `'inverse'` model from 1 meter, as sound fades in air, pans by the direction of each voice around the head and turns the Doppler effect on with 343 meters per second for the speed of sound.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics3d.newCamera({position = {0, 1.7, 4}})
        self.fan = audio.play(assets.load('audio/fan.ogg'), {loop = true, position = {4, 1, -6}})
    end,
    update = function(self, dt)
        audio.setListener(self.camera:audioListener())
    end,
})
```

A node of a [3D node tree](../3d/nodes.md#components) plays its sounds with a `sound3d` component, which follows the node with its turn, and hears with a `listener3d` component, so a radio on a moving car sounds from the car without code that moves its voice. The property `startAt` begins the sound partway, as `startAt` does for `audio.play`, so a cutscene that the player skips into and a radio that plays since the level began sound from the matching point.

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
tree:add({position = {0, 0, -20}, components = {sound3d = {sound = 'audio/engine.ogg'}}})
tree:add({position = {0, 1.7, 0}, components = {listener3d = {}}})
```

A voice can face a direction and sound louder in front of it, like a speaker or a horn, through a cone. The `innerAngle` and `outerAngle` span the whole cone in radians around the `direction` of the voice. A listener inside the inner angle hears the full volume, a listener outside the outer angle hears `outerGain` with its highs at `outerHighGain`, and between them both blend, so a speaker sounds quieter and muffled from behind. A voice without a cone sounds the same in every direction.

```lua
local audio = require('haylen.audio')

radio.emitter = {position = {0, 1, -3}, direction = {0, 0, 1}, cone = {innerAngle = math.rad(60), outerAngle = math.rad(200), outerGain = 0.25, outerHighGain = 0.3}}
```

### How the volume falls

The function [`audio.setSpatialization(settings)`](../lua-api/audio.md#audiosetspatializationsettings) picks the fade model and its distances for one space, the plane unless `space` names the world. Every model measures the distance `d` clamped between `minDistance` and `maxDistance`. A voice within `minDistance` plays at full volume.

| Model | Volume at distance `d` |
| --- | --- |
| `'linear'` | `1 - rolloff * (d - minDistance) / (maxDistance - minDistance)`. With a rolloff of `1`, it reaches silence at `maxDistance`. |
| `'inverse'` | `minDistance / (minDistance + rolloff * (d - minDistance))`. This is the natural fade of sound, which never reaches silence. |
| `'exponential'` | `(d / minDistance) ^ -rolloff`. |

The models `'inverse'` and `'exponential'` need a `minDistance` above `0`. They keep the volume they reach at `maxDistance` for every voice farther away. The `'linear'` model, the default of the plane, suits most 2D games, because a sound off the screen should fall silent. The `'inverse'` model, the default of the world, from 1 meter to 500 meters, is how sound fades in air. The function `audio.distanceGain(distance, space)` returns the volume of a distance, such as for a chart of the fade.

The air also takes the highs of a far voice, so a distant thunder sounds dull. The setting `airAbsorption` gives the decibels of the highs above 5000 hertz that a voice loses in every unit of distance past `minDistance`, up to `maxDistance`. The world loses 0.05 decibels in every meter, as air does, and the plane keeps its highs, so a 2D game sounds as it did unless it asks for the air.

```lua
local audio = require('haylen.audio')

audio.setSpatialization({space = 'world', airAbsorption = 0.1})
audio.setSpatialization({airAbsorption = 0.005})
```

### Pan and the Doppler effect

A voice on the plane pans by its offset along the right of the listener, measured against `panDistance`, and adds its own `pan`. So a voice to the right sounds on the right, and a voice straight above or below the listener of a 2D world stays in the center. A voice in the world pans by its direction from the listener: the pan is the sine of the angle between that direction and the front of the listener, so a voice straight to the right plays only on the right, a voice in front or behind stays in the center, and a voice closer than `panDistance` moves toward the center as it reaches the head. The pan lowers only the ear away from the side of the voice.

The Doppler effect is the rise in pitch of a sound that comes closer and the fall of one that moves away. It is on when `doppler` is above `0`, which is the default of the world and not of the plane. The engine takes how fast the listener and each voice move toward each other along the line between them: the `velocity` that the app gives the listener, and the `velocity` of each voice, which the engine measures from its movement between frames unless its emitter gives one, so an app only moves the voices. The new pitch is `(speedOfSound + doppler * listenerSpeed) / (speedOfSound - doppler * voiceSpeed)`, where each speed counts toward the other side. It stays within two octaves up or down. The property `pitch` of a voice keeps returning the pitch the app set, without the shift.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')
local scene = require('haylen.scene')

-- A car drives past the listener from left to right and its pitch drops as it passes.
audio.setSpatialization({doppler = 1, speedOfSound = 3430})
audio.setListener({})
local car = audio.play(assets.load('sfx/car.ogg'), {loop = true, x = -2000, y = 100})

scene.push({
    x = -2000,
    update = function(self, dt)
        self.x = self.x + 600 * dt
        car.position = m.vec2(self.x, 100)
    end,
})
```

### Binaural sound

Two speakers can only place a sound between them, but two ears tell where a sound comes from all around the head. A sound from the right reaches the right ear first and the left ear up to about 0.7 milliseconds later, the head shades the far ear so it hears the highs more quietly, and the folds of the outer ear and the shoulders add short echoes that carve notches into the highs, which move as the sound rises or goes behind. A head-related impulse response, an HRTF, records all of this for one ear and one direction. Playing a sound through the responses of its direction makes headphones sound like the place itself, so a step behind the player sounds behind, and a bird above sounds above.

The panning model of a voice decides whether it plays binaural. The model `'hrtf'` always plays binaural, `'speakers'` always pans to the speakers, `'auto'` plays binaural while the platform reports headphones, and `'inherit'`, the default, takes the model of the bus, where `master` resolves it to `'auto'`. So by default a game sounds around the head on headphones and pans as before on speakers, a bus or a voice changes it, and only positional voices on a stereo output play binaural, since a surround layout already has speakers around the listener.

The engine asks the route of the output for the headphones when the audio starts, whenever the route changes and whenever the app becomes active again, since the route can move while the output of an app in the background is stopped. Each platform tells it in its own way, and the engine counts an output as headphones only where the system names its kind.

| Platform | How the headphones are known |
| --- | --- |
| iOS, iPadOS, tvOS, visionOS and Mac Catalyst | The ports of the route of the audio session: wired headphones are headphones, the speakers of the device, the earpiece, HDMI, AirPlay, a car and line out are speakers, and Bluetooth and any other port, such as USB, are unknown. |
| macOS | The default output of Core Audio: HDMI, DisplayPort and AirPlay are speakers, the output of the Mac itself tells its headphones jack from its speakers, and Bluetooth and any other output, such as USB, are unknown. |
| Android | The outputs of the device: wired and USB headphones and headsets, and from Android 12 the headsets of Bluetooth LE, are headphones while any of them is connected, since Android plays the media of apps on them before its speakers, a device of Bluetooth A2DP makes the route unknown, and otherwise the speakers play. |
| Windows | The form factor of the default output, as its driver describes it: headphones, a headset or a handset are headphones, and speakers, line level, S/PDIF and displays are speakers. |
| Linux | The port that plays the default output of the sound server, through the client library of PulseAudio, which PipeWire also serves and which the engine loads at run time: a port of headphones or of a headset is headphones, a port of speakers, line out, S/PDIF, HDMI, a television or a car is speakers, and a port without a kind is unknown. The kind of a Bluetooth port is the class that the device announces. A system without the library from version 14 or without a sound server leaves the headphones unknown. |
| Web | Unknown. Browsers tell a page nothing about the kind of device that plays its audio. |

A Bluetooth output of the audio profile A2DP may be a pair of headphones or a speaker, and Apple platforms and Android name no kind for it, so the headphones are unknown there. Where the headphones are unknown, `'auto'` pans to the speakers, so a person on a Bluetooth speaker never hears a game binaural, and an app that knows better, such as one with a setting for headphones, picks `'hrtf'` itself.

The engine builds the responses of an average head itself, at the sample rate of the audio, the first time a voice plays binaural. Each ear hears the voice with the delay that the path around a sphere of a head takes, its highs fade as the head stands between, and the echoes of the outer ear and the shoulder move with the elevation and with front and back. An app or a plugin can give the voices other responses with `audio.newHrtfSet` and `audio.setHrtfSet`, such as a set measured on a person, which the [reference](../lua-api/audio.md#binaural-sound) describes.

A set of responses that ships with an app is a `.hrtf` file of its content, which loads as the asset type `hrtfSet` on a worker thread. The file holds, in little-endian order, the magic `HRTF`, the version 1, the sample rate, the length of a response and the count of directions as 32-bit integers, and then for each direction its azimuth and its elevation in radians and the samples of the left ear and then the right ear as 32-bit floats. The azimuth is 0 ahead and grows to the right, and the elevation is 0 on the horizon and grows up. The reader checks every count against the bytes of the file before it reads them, so a file that is damaged fails with the sentence that it is damaged or was not made by this version of Haylen, and the sample rate of the file must be the sample rate of the audio, 48000 hertz unless a C++ app sets another. Sets measured on people and dummy heads are often shared as SOFA files, which a plugin loads at run time as an asset type of its own that it adds through `haylen.assets.Types` and hands to the binaural voices through the service `haylen.audio.Mixer`, while a script of the app converts such a set into this format, resampled to the rate of the audio, or hands its responses to `audio.newHrtfSet`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

-- The responses that a person measured play every binaural voice that starts from now on.
audio.setHrtfSet(assets.load('heads/listener.hrtf'))
```

Each binaural voice plays through a convolution in blocks of 64 frames, so it reaches the output one block later than a voice that pans. Between the measured directions the engine blends the three nearest responses with their delays, and when a voice moves, the next block fades from the old responses to the new ones while the delay of each ear glides, so a voice that circles the head never clicks. A voice closer than a meter also plays louder in the near ear than in the far one, since each ear has its own distance from it. At most 16 voices play binaural at once, the loudest first, and the others play as a balance of the ears.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')
local scene = require('haylen.scene')

-- A bee circles the head of the listener and rises and falls as it flies.
local bee = audio.play(assets.load('sfx/bee.ogg'), {loop = true, position = {0, 0, -1}, panningModel = 'hrtf'})

scene.push({
    angle = 0,
    update = function(self, dt)
        self.angle = self.angle + dt
        bee.position = m.vec3(math.sin(self.angle), 0.5 * math.sin(self.angle * 3), -math.cos(self.angle))
    end,
})
```

## Acoustics

Acoustics are what the places of a world do to its sound: a wall between the listener and a voice muffles it, a cave adds its echoes to the steps inside it, and a voice that leaves the cave sounds dry again. The mixer offers four parts for this, which work on every platform and from C++ and Lua alike: the occlusion of a voice, the sends of a voice to other buses, zones that route and send the voices inside them, and the effect of early reflections. A plugin that provides the mixer of the app hears every one of them through the [mixer for plugins](#the-mixer-for-plugins-of-any-language).

### Occlusion

The occlusion of a positional voice tells the mixer what lies between it and the listener, as two shares from `0` to `1`. The direct share lowers what the listener hears straight from the voice and muffles its highs more than its lows, the way a wall lets the bass of music through, so `1` silences the direct sound. The reverb share lowers what the voice sends to reverb buses, since a voice in another room reaches the reverb of the room of the listener less. A voice without a place takes no occlusion, because it stands nowhere.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true, position = {0, 1, -6}})

-- The door closes between the listener and the radio.
radio.occlusion = {direct = 0.7, reverb = 0.3}
```

An app sets the occlusion itself, such as from the doors it knows, or lets the bodies of a 3D world set it, as [occlusion from 3D physics](#occlusion-from-3d-physics) shows.

### Sends

A voice plays on its own bus and can also send a share of itself to other buses, such as a bus whose [effects](#effects) hold a reverb. The voice reaches each bus once, its own bus at its volume and every send at its level, so the dry sound and the room sound mix like two cables from one mixing desk. The method `voice:setSend(bus, level)` sets a send, and a level of `0` ends it. The property `voice.bus` moves the voice to another bus while it plays.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.addBus('hall')
audio.addBusEffect('hall', audio.newEffect('reverb', {roomSize = 0.8, wet = 1, dry = 0}))

local steps = audio.play(assets.load('sfx/steps.ogg'), {loop = true, position = {0, 0, -2}})
steps:setSend('hall', 0.4)
```

### Zones

A zone is an area of a space, a box or a sphere, that changes the positional voices inside it: it routes them to its bus, sends them to its reverb bus, or both. A cave, a hall or a car is a zone. The send of a zone grows from nothing at its edge to its level at `blend` meters inside, so a voice that walks into the cave takes its echoes in step by step, and where zones overlap the zone of the highest `priority` wins, such as a closet inside a hall. The mixer places the voices in the zones once per frame, together with their positions. A voice that leaves every zone goes back to its own bus and keeps the sends that the app gave it.

```lua
local audio = require('haylen.audio')

audio.addBus('cave')
audio.addBusEffect('cave', audio.newEffect('reverb', {roomSize = 0.9, wet = 1, dry = 0}))
audio.addBusEffect('cave', audio.newEffect('earlyReflections', {roomSize = 12, wet = 1, dry = 0}))

-- The voices in the cave send their sound to its reverb, fading in over the first two meters.
local cave = audio.addZone({center = {0, 2, -30}, halfExtents = {12, 4, 10}, reverbBus = 'cave', send = 0.6, blend = 2})
```

A zone lives until `zone:remove()` or the end of its owner, a scene by default, and `zone:set(options)` moves or resizes it.

### Early reflections

The first echoes of a room reach the ear a few milliseconds after the sound, from the walls nearest to it, and they tell the size of the room before the reverb fills it. The effect `earlyReflections` plays eight such echoes, each later and quieter, spread across the channels, at the times that sound takes to cross a room of `roomSize` meters, and `damping` softens their highs, as soft walls do. A long reverb after it on the same bus makes the room whole.

```lua
local audio = require('haylen.audio')

audio.addBus('room')
audio.addBusEffect('room', audio.newEffect('earlyReflections', {roomSize = 8, damping = 0.4, wet = 0.5}))
```

### Occlusion from 3D physics

The bodies of a 3D world can set the occlusion of the voices themselves. The method `world:addSoundOcclusion` of [`haylen.physics3d`](../lua-api/physics3d.md#soundocclusion3d) makes an occlusion that casts, after every step and in one batch on the workers, five rays from the listener to each voice it follows: one to the voice and four to points around it. The share of the rays that bodies block sets the occlusion of the voice, so a voice half hidden by a pillar sounds half muffled, and the change glides over `smoothing` seconds, so a voice that passes behind a column fades instead of snapping. The occlusion runs in C++, so a hundred voices cost no call of Lua each.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local occlusion = world:addSoundOcclusion({direct = 0.9, reverb = 0.5, ignore = {player}})
local engine = audio.play(assets.load('sfx/engine.ogg'), {loop = true, position = {4, 0, -12}})
occlusion:add(engine)
```

## Sessions and interruptions

The output runs at 48000 Hz in stereo by default, as `audio.sampleRate()` and `audio.channels()` tell. The engine owns the audio context and the playback device. So it decides how the app shares the speaker with the system and with other apps.

### The audio session

The system groups the sound of an app in an audio session, which decides what the silent switch and other apps do while the app plays. The session of an app is the sum of requests that their owners make: the app through `haylen.json`, and scripts and plugins through `audio.addSessionRequest`, such as a voice chat that records or a player of a plugin that speaks over the game. The engine combines the requests with three rules:

- The strongest category wins, from `'ambient'` to `'soloAmbient'` to `'playback'`, and recording wins over every category, since only a session that records takes the microphone.
- The voice mode, which tunes the input and the output for a call, is on while any request asks for it.
- The session mixes with other apps only while every request mixes.

The key `audio.session` of `haylen.json` picks the category of the request of the app.

| `session` | Silent switch | Other apps | Use it for |
| --- | --- | --- | --- |
| `'ambient'` | Silences the app. | Keep playing, mixed with the app. | Games, so a player can listen to their own music. This is the default. |
| `'soloAmbient'` | Silences the app. | Stop. | Games whose sound is part of the play. |
| `'playback'` | Keeps playing. | Stop, unless `mixWithOthers` is `true`. | Music players, radios, meditation and other apps that play audio as their purpose. |

```json
{
    "name": "Night Radio",
    "identifier": "com.haylen.app.nightradio",
    "audio": {"session": "playback", "mixWithOthers": false}
}
```

The key `mixWithOthers` is `false` by default. Only the `'playback'` category takes `true`, because `'ambient'` always mixes and `'soloAmbient'` never does. An unknown category raises `The key "audio.session" of "haylen.json" needs "ambient", "soloAmbient" or "playback", not "<value>".`, and `mixWithOthers` with another category raises `The "audio.mixWithOthers" option in "haylen.json" needs the "session" value "playback".`.

The request of the app counts only while a voice of a bus that holds the session plays, so an app that plays nothing yet leaves the music of other apps alone. Every bus holds the session by default, and `audio.setBusSession(bus, 'leave')` lets the sounds of a bus play without it, such as the clicks of the interface. A session without a request that counts is inactive, and it mixes with other apps.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

-- The clicks of the menus never stop the music of another app.
audio.setBusSession('ui', 'leave')

-- A voice chat records and talks as a call while the scene lives, and the game ducks under it.
local call = audio.addSessionRequest({category = 'playback', record = true, voice = true, yield = 'duck'}, {owner = scene})

events.on('audioSessionChanged', function(event)
    print('The session is now', event.category, event.record, event.yield)
end)

-- The chat ends, and the session goes back to what the other requests ask for.
call:disconnect()
```

A request also tells the mixer of the app how to yield to what its owner plays, with `yield`. The mixer takes the strongest yield of the requests: `'none'` changes nothing, `'duck'` lowers the whole mix to a quarter of its volume over a quarter of a second, and `'pause'` holds every voice, the ones that start under it too, until no request asks for it. The function `audio.session()` returns the combined session with its yield, and the event `audioSessionChanged` tells every change. The [reference of `haylen.audio`](../lua-api/audio.md) lists every option.

Each platform applies the combined session through the service `haylen.platform.AudioSession`, so the audio library of the engine never sets the session itself:

| Platform | What the session sets |
| --- | --- |
| iOS, iPadOS, tvOS, visionOS and Mac Catalyst | The category of `AVAudioSession`: `ambient`, `soloAmbient`, `playback`, or `playAndRecord` while a request records, which plays on the speaker of a phone and on the headphones of Bluetooth. The voice mode is the mode `voiceChat`, which UIKit has only for a session that records, and a session that mixes takes the option `mixWithOthers`. The session stays active from the first state on, also while it is inactive in the engine, when it plays as `ambient`, since UIKit refuses to deactivate a session whose output runs, and a restart of the output finds it as it left it. |
| Android | The audio focus, which a session that does not mix holds while the activity is in the foreground, and in the background while the app plays there, so the music of another app stops while the app plays. A session that mixes holds no focus, so an `'ambient'` game plays along with the music of another app. The focus names the usage `game`, `media` for a `'playback'` session or `voiceCommunication` in the voice mode. The voice mode also puts the audio of the device in the mode of a call while the activity is in the foreground and opens the output again with the usage `voiceCommunication` and the content type `speech`, while the output plays with the usage `game` and the content type `sonification` otherwise. Android has no session that records, since a microphone plugin opens its own input. |
| macOS, Windows, Linux and the web | Nothing, since these systems have no audio session, so the session of the engine only tells scripts and plugins what the requests ask for and makes the mixer yield. |

A system that refuses the session, such as a session that records on a device without a microphone, leaves the app with the session it had, and the log says why.

### Interruptions

The system can take the audio away, for a phone call, an alarm, Siri or another app. An interruption goes through these steps:

1. The engine stops the output and pauses every voice, for a reason of its own. A voice that starts while the interruption lasts, such as a sound of a node that comes on, waits with the others.
2. It publishes the event `audioInterrupted`, and `audio.interrupted()` returns `true` until the interruption ends.
3. When the interruption ends, the engine applies the audio session again, which makes it active again on iOS, and opens the audio device again.
4. The engine starts the output again unless the app is in the background, resumes the voices and publishes `audioResumed`.

An interruption that ends while the app is not active waits until the app is active again, because iOS gives the audio back only to an active app. When the system still refuses the audio at that moment, the interruption ends all the same. The app then goes on [without an audio output](#without-an-audio-output) until the system gives the audio back.

When the output moves to another device, such as headphones that are unplugged, the engine publishes `audioRouteChanged`. A music player pauses its track there. Every output tells the moves of its route the same way, the system outputs through the audio library of the engine and the audio outputs of a page or a port through the count of moves of `haylen.audio.Output`, and the engine opens the output again in the same frame where the new route has other speakers for the mix. The first speakers that an output learns are no move, such as those that a page reads once the first output of the app made its audio context, since the app heard no route before them. The [events by platform](../core/lifecycle.md#events-by-platform) list what each platform reports. When iOS, tvOS or Mac Catalyst reset their media services, every audio output of the app falls silent. The engine publishes this as the event `audioServicesReset` and opens the audio device again, as `audio.restartOutput()` does.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')

events.on('audioInterrupted', function()
    -- A call came in, so the run pauses too and the player comes back to the pause menu.
    haylen.setPaused(true)
end)

events.on('audioResumed', function()
    print('The audio is back.', audio.interrupted())
end)

events.on('audioRouteChanged', function()
    print('The headphones changed.')
end)
```

Interruptions reach the engine in two ways, and both take the same path:

- The miniaudio device reports the interruptions and route changes of the iOS audio session, and the route changes of AAudio, and the audio output of a page or a port counts the moves of its route.
- The platform reports what the device cannot see, which the engine publishes as the events `interruptionBegan` and `interruptionEnded`. These also make the app inactive while they last.

On Android the activity turns the audio focus into those events. A loss of focus, lasting or short, begins an interruption. A gain of focus ends it, including the focus that the activity asks for again when it comes back to the foreground, and a session that mixes again lets go of the focus and ends the interruption, since the app then plays along with the app that took it. A short loss that lets the app duck does not interrupt the audio, since the system lowers its volume instead. When the device and the platform report the same interruption, the engine pauses and resumes once and publishes each event once. C++ hosts report device events of their own with `Mixer::reportDeviceEvent`, from any thread.

### The background

When the app goes to the background, the engine stops the audio output, unless the app [plays in the background](#playing-in-the-background). It starts the output again when the app comes back, unless an interruption still holds it. On the web, a page that pauses the app with the request `pause` of the [editor contract](../tools/build.md#the-editor-contract) suspends the output the same way. The app stays suspended until the page resumes it and the tab shows.

### Playing in the background

A music player, a radio, a podcast app or a meditation app keeps playing when the person leaves it. On iPhones, iPads, Apple TVs, Vision Pro and Android, the system lets an app play in the background only when the app declares it to the system. The engine reads that declaration while the app starts, and keeps the output running in the background exactly when the app declared it. A platform that keeps every app running in the background, a Mac, a Windows or Linux desktop and a browser, lets every app play there.

| Platform | What the app declares |
| --- | --- |
| iOS, iPadOS, tvOS and visionOS | The mode `audio` of `UIBackgroundModes` in the `Info.plist` of its bundle, which the engine reads at run time. The system plays only the `'playback'` session in the background, so the app also sets `audio.session` to `'playback'`, and an app that declares the mode with another session logs a warning once it goes to the background. While the session plays, UIKit lets the app run, and the engine runs its frames ten times a second from a timer, since the display link stops there. Once the sound stops, UIKit suspends the app. |
| Mac Catalyst and macOS | Nothing. A Mac keeps every app running in the background, so its sound plays on. |
| Android | A service of the type `mediaPlayback` in the merged manifest, which the engine reads at run time through `PackageManager`. Android 8.1 and 9 record no type of a service, so there the engine reads the permission `FOREGROUND_SERVICE_MEDIA_PLAYBACK`, which every manifest that declares such a service for Android 14 holds. The service keeps the app in the foreground while it plays, so Android neither freezes nor ends it, and the activity keeps the audio focus in the background. Google Play asks apps with a foreground service to declare its type in the Play Console. |
| Windows and Linux | Nothing. A minimized window keeps running and plays on. |
| Web | Nothing. A hidden tab keeps running the app from timers, which browsers do not slow down while the page plays sound. Safari on iPhones and iPads suspends the page when the browser leaves the screen, which stops its sound, and a browser that freezes or discards a hidden tab stops it as well. |

A plugin that plays in the background, such as one that shows what plays in the controls of the lock screen and the media notification, brings the declaration with its contributions: the `infoPlist` key on Apple platforms and the service in the manifest of its Android module, as the [plugins guide](../reference/plugin-json.md#contributions) describes. An app that plays in the background without such a plugin adds the mode itself, and on Android it needs a module with the service, since the foreground service runs code of its own:

```json
{
    "name": "Night Radio",
    "identifier": "com.haylen.app.nightradio",
    "audio": {"session": "playback"},
    "lifecycle": {"halt": "never"},
    "platforms": {"ios": {"infoPlist": {"UIBackgroundModes": ["audio"]}}}
}
```

The engine keeps the output running in the background while a voice plays, and stops it once no voice plays there, so the system may suspend an app whose sound ended or paused. A voice that starts again in the background, such as from the play button that a plugin shows on the lock screen, brings the output back. The rest of the app follows the [lifecycle options](../core/lifecycle.md#halting-the-app): with `halt` left at `'background'`, scenes, timers and tweens stand still while the sound plays on. A player that moves to the next track in the background sets `halt` to `'never'`, so its timers and the end of each track keep running there. An app that mutes itself with `muteOnFocusLoss` is muted in the background as well. The function [`audio.setBackground`](../lua-api/audio.md#audiosetbackgroundenabled) turns the background off and on again while the app runs, within what the app declared, such as for a game whose radio alone plays on there or a desktop game that goes quiet when its window is minimized.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local events = require('haylen.events')

local voice = audio.playMusic(assets.load('music/harbor.ogg', 'sound', {stream = true}))

events.on('appBackground', function()
    print(audio.background() and 'The radio plays on while the app is away.' or 'The radio waits until the app comes back.')
end)

events.on('radioClosed', function()
    voice:stop()
    audio.setBackground(false)
end)
```

### The browser

On the web, the engine plays through an audio output of its own, which is the only output that miniaudio has there. It works like this:

- The mixer runs on the thread of the module like the rest of the app, the page or the worker of the Worker mode, and mixes blocks of 256 frames.
- The mixer posts the blocks over the message port of an `AudioWorkletNode`.
- Its processor, the file `haylen-audio-worklet.js` next to the runtime script, keeps them in a small ring and plays them on the audio thread of the browser.
- The processor answers with the frames it played, so the page mixes new blocks until 50 ms of sound wait ahead of the output again.

A frame of the app that takes much longer than usual therefore does not starve the output. The page keeps one `AudioContext` for each sample rate from the first output on, and loads the processor into it once. An app that runs again in the same page, such as after a restart or a run of an editor, plays on that context, which the player already unlocked. A context whose outputs all stopped waits suspended, the processor of an output that closed ends, and one change of the state of a context runs at a time, since WebKit refuses a suspend while a resume is under way. The contexts close only when the page disposes of the runtime, as [the editor contract](../tools/build.md#ending-the-runtime) describes. The output needs no `SharedArrayBuffer`, no COOP or COEP headers and no WebAssembly threads. Browsers offer `AudioWorklet` only to pages served over `https` or from `localhost`. On any other page, such as one served over plain `http` from the network address of a computer, the app runs [without an audio output](#without-an-audio-output). The console says why. The `audio` entry of [`onStats`](../tools/build.md#runtime-api) reports whether the output is available, its state, the sound waiting in it and the render quanta it played without samples.

Browsers keep audio silent until the player interacts with the page. The runtime resumes the output at every tap, click or key while the app plays in the foreground. This also brings the sound back after Safari on iOS suspends it for an interruption. Until the unlock, the output fills its 50 ms and then asks for no more blocks. So voices that started earlier, such as the menu music, begin when the player first clicks or taps. The engine adds no unlock screen of its own. A web app whose first screen matters for sound should wait for a click, as a title screen with a start button does.

## Recording the microphone

The microphone of the device is an optional capability, so a plugin of the microphone brings it, with its permission, and provides the audio input `haylen.audio.Input`. The engine records through whichever plugin provides it, so the code of the app stays the same on every platform. [`audio.openInput`](../lua-api/audio.md#audioopeninputoptions) opens a recording, whose samples arrive in an [`AudioStream`](../lua-api/audio.md#audiostream) that the app reads, measures or plays.

```lua
local audio = require('haylen.audio')

-- The plugin of the microphone asks for its permission first, through its own Lua API.
local input = audio.openInput({processing = 'voice', owner = scene})
print(input.sampleRate, input.channels)

-- The app hears itself, as a voice chat that checks the microphone does.
input.stream:play({bus = 'ui'})
```

- **The session.** While a recording is open, the [audio session](#the-audio-session) records, and a recording that processes the voice holds the session alone as a call does, with the voice mode on.
- **How the samples cross.** The thread of the microphone writes 32-bit float samples into the ring of the stream, which never allocates, locks or waits there. Samples that the app does not read in time are dropped, so the microphone never waits for the app.
- **When it fails.** Without a plugin of the microphone, `audio.openInput` fails with the code `unsupported`, and while the person has not granted the microphone, the plugin fails it with `denied`. A recording that stops working, such as a microphone that the person unplugs, says why in `failure`.
- **When it ends.** A recording ends with its owner and with `close`, and its stream keeps the samples that arrived before.

## Recording the mix

A tap hears the mix of the master bus, the sound that the output plays, so an app records its own sound together with a capture of its screen, or hands its sound to a plugin that streams or saves it. [`audio.tapMaster`](../lua-api/audio.md#audiotapmasteroptions) opens one.

- **What a tap hears.** The mix as it leaves the master bus for the output, after the effects of every bus and the mute of the output. A tap hears the same frames on every platform: the audio device of a desktop or a phone, the output of a browser page or of a port, and the time that a mixer without an output keeps. While the output is stopped, such as in the background, no frames arrive. The tap hears each block when the mix makes it, a little before the output plays it, so the part of the last block that the output still holds when it stops never plays.
- **How the frames cross.** The thread that mixes writes every block into a ring of the tap, which the tap allocates once when it opens. It never allocates, locks or waits there. A reader that falls behind loses the newest frames, which the tap counts in `dropped`, and the mix goes on.
- **How Lua reads them.** The app reads a tap once per frame, and one call takes every frame that arrived since the last read, as a string of float samples or into a float buffer. So the sound never reaches Lua one block at a time.
- **What it costs.** Nothing while no tap is open, besides one check for each block the mix makes. Each open tap costs one copy of the mix.
- **When it ends.** A tap ends with its owner, with `close`, when nothing holds it any longer and when the app ends. A closed tap keeps the frames that wait in it.

```lua
local audio = require('haylen.audio')
local scene = require('haylen.scene')

-- Keeps the last frames of the mix of the scene in memory, for a clip that the player shares.
scene.push({
    enter = function(self)
        self.tap = audio.tapMaster({owner = self})
        self.parts = {}
    end,
    update = function(self, dt)
        self.parts[#self.parts + 1] = self.tap:read()
        if #self.parts > 600 then
            table.remove(self.parts, 1)
        end
    end,
})
```

A plugin reaches the same tap from C++ with `Mixer::tapMaster`, as [From C++](#from-c) shows, and reads it on a thread of its own, such as the thread of an encoder.

## Measuring the sound

An analyzer measures the sound of a bus, a voice or the whole output, for visualizers, lights that pulse with the music and effects that react to the sound in 2D and in 3D. It is an effect that lets the sound through as it is, so [`audio.newEffect('analyzer', options)`](../lua-api/audio.md#analyzer) makes one and `audio.addBusEffect` or `voice:addEffect` attaches it like any effect. On the `master` bus it measures what the output plays.

- **What it computes.** The mixer mixes the channels down to one and keeps the last `size` samples, 2048 by default. Every quarter of them, it multiplies them by a Blackman window, turns them into their spectrum with a fast Fourier transform and keeps the share `smoothing` of the earlier spectrum, so bars move smoothly instead of flickering. A spectrum holds `size / 2` bins, and each bin covers `sampleRate / size` hertz, which the property `binWidth` gives.
- **How the app reads it.** The methods `frequencies` and `waveform` write the newest spectrum and the newest samples into float buffers of [`haylen.collections`](../lua-api/collections.md). The spectrum reads as levels from `0` at `minDecibels` to `1` at `maxDecibels`, which a bar or a light takes as it is.
- **How the numbers cross.** The mixer publishes each spectrum into one of three slots, and a read takes the newest slot that is ready. Neither side waits for the other, and neither one allocates.
- **What it costs.** One transform of `size` samples for every quarter of them, on the thread that mixes, and one copy of the values for each read. Pick the smallest size that separates the frequencies the app needs: 256 bins of a size of 512 are enough for bars that react to the music.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')
local scene = require('haylen.scene')

-- A light that pulses with the bass of the music.
scene.push({
    enter = function(self)
        self.analyzer = audio.newEffect('analyzer', {size = 512, smoothing = 0.6})
        audio.addBusEffect('music', self.analyzer)
        self.levels = collections.newFloatBuffer(self.analyzer.bins)
    end,
    update = function(self, dt)
        self.analyzer:frequencies(self.levels)
        local bass = (self.levels[2] + self.levels[3] + self.levels[4]) / 3
        print(string.format('The light shines at %.2f.', bass))
    end,
    exit = function(self)
        audio.removeBusEffect('music', self.analyzer)
    end,
})
```

### The waveform of a whole sound

An analyzer measures what plays now. To draw a whole sound at once, such as the outline of a track in a player or a clip in an editor, [`sound:waveformAsync(columns)`](../lua-api/audio.md#soundwaveformasynccolumns-options) reads the whole sound on worker threads and resolves with the lowest and the highest sample of each of `columns` equal columns of its time. A streamed sound reads its file in ranges, so a song of any length measures in bounded memory. Pick a count of columns near the pixels that the drawing takes, or a few thousand for a drawing that zooms. The [`soundView`](../lua-api/ui.md#media) of the UI draws this waveform with its playhead.

```lua
local assets = require('haylen.assets')
local async = require('async')

local song = assets.load('music/theme.ogg', 'sound', {stream = true})
async.spawn(function()
    local waveform = song:waveformAsync(512):await()
    for column = 1, #waveform.low do
        print(column, waveform.low[column], waveform.high[column])
    end
end)
```

## Without an audio output

An app never stops because it has no audio output. These cases leave the mixer without one:

- A computer without an audio device.
- An iOS audio session that another app holds.
- A web page served over plain `http`, where the browser offers no `AudioWorklet`.
- A web page whose browser refuses the audio context of the output or the processor that plays it. The page tells the engine as soon as it knows, also after the output opened, as in the [Worker mode](../tools/build.md#hosting-the-runtime), where the output opens before the page answers.

The app runs as usual. The log writes one warning, and `audio.outputAvailable()` returns `false`, so an app can tell the player that its sound is off. The warning says that the app could not open the audio output and runs without sound until the system allows it, and then what the person can check for the problem that the system reported: no audio device, a system that denied the output, another app that holds the output for itself, an output that does not play the sample rate or the channels of the app, a system out of memory, or another failure of the system. The audio output of a browser or a port gives its own sentence, such as the page that the browser served over plain `http`.

Without an output the mixer keeps time by itself. Every frame it mixes the time that passed and throws the samples away. So everything goes on exactly as it would out loud. Voices play to their end, loops repeat, and fades and crossfades finish. Effect tails ring out, the voice limit stops the voice with the lowest priority, and positional voices follow the listener. Time stands still for the audio while the app is in the background or an interruption holds it, as it does with an output.

An interruption that ends while the system still refuses the audio ends all the same. The voices resume, the engine publishes `audioResumed`, the log warns once and the app goes on without an output. Whenever the app becomes active and whenever an interruption ends, the engine tries again to open the output, without a new warning. So the sound comes back as soon as the system offers it.

The system may also take long to open the device, or never answer. For example, the iOS simulator blocks inside AudioToolbox while it opens the device, when the audio service of the Mac hangs. The system ends an app that waits for that on its main thread. So the engine opens the device on a thread of its own, when the app starts and whenever it opens the output again. Meanwhile the frames go on without sound, as `audio.outputOpening()` tells, and the app plays sound from the first frame after the device opened. A device that does not answer within 3 seconds of frames makes the log write one warning, and the log tells when the device answers at last. Browsers have no threads, and the output of a page opens at once. Tests simulate a device that refuses to open or never answers with the output that `test::TestDevice::setAudioOutput` gives the headless platform, as the [testing guide](../tools/testing.md) describes.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

local function showSoundHint()
    if audio.hasDevice() and not audio.outputAvailable() then
        print('This device plays no sound right now.')
    end
end

showSoundHint()
events.on('appActive', showSoundHint)
```

## The Haylen Island sound module

The file `samples/games/tiny-island/source/systems/sound.lua` wraps `haylen.audio` in four functions that the rest of the game calls by name. It is a small model for the sound module of an app. Here it is with a few of its sounds and tracks.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local sound = {}

-- Every effect by name, with its bus, its recordings and an optional volume.
local effects = {
    click = {bus = 'ui', files = {'ui/click.ogg'}},
    chop = {bus = 'sfx', files = {'effects/chop.ogg', 'effects/wood-hit-1.ogg', 'effects/wood-hit-2.ogg', 'effects/wood-hit-3.ogg'}},
    footstep = {bus = 'sfx', files = {'effects/footstep-1.ogg', 'effects/footstep-2.ogg', 'effects/footstep-3.ogg', 'effects/footstep-4.ogg'}, volume = 0.35},
    dawn = {bus = 'ui', files = {'jingles/dawn.ogg'}},
}

local music = {menu = 'music/menu.mp3', day = 'music/day.mp3', gameOver = 'music/game-over.mp3', night = 'ambient/night.ogg'}

local function load(file)
    return assets.load('audio/' .. file)
end

-- Picks one recording, varies its pitch and places it in the world when the caller gives a position.
function sound.play(name, x, y)
    local effect = effects[name]
    local file = effect.files[math.random(#effect.files)]
    local options = {bus = effect.bus, volume = effect.volume or 1, pitchVariation = 0.08}
    if x then
        options.x = x
        options.y = y
    end
    return audio.play(load(file), options)
end

function sound.loop(file, volume)
    return audio.play(load(file), {bus = 'ambience', volume = volume, loop = true, fadeIn = 1})
end

function sound.music(name, fade)
    local track = assets.load('audio/' .. music[name], 'sound', {stream = true})
    audio.playMusic(track, {fade = fade or 1.5, loop = name ~= 'gameOver'})
end

function sound.stop(voice)
    voice:stop({fadeOut = 0.5})
end

return sound
```

- Effects with several recordings, such as `chop` or `footstep`, pick one at random on each play.
- Gameplay sounds such as chopping, hits and footsteps pass their position, so they pan and fade with their distance to the player. Interface sounds pass none.
- The campfire starts its crackle with `sound.loop` on the `ambience` bus, with a fade in of one second. When the fire is destroyed, `sound.stop` fades the crackle out over half a second.
- The menu plays the track `menu`, and a run starts with `day`. Dusk crossfades to the `night` ambience over 3 seconds, and dawn crossfades back. The game over track plays once without looping.

The rest of the game completes the picture:

- The file `systems/game.lua` places the listener on the player every frame with `audio.setListener`, and keeps the default distances of 100 and 1500 world units.
- The file `systems/preferences.lua` turns the two volume sliders of the settings screen into bus volumes. The music slider sets the `music` bus, and the effects slider sets `sfx`, `ui` and `ambience`. The sliders call it on every frame they move, and the values reach storage when the settings screen closes.
- The file `content/preload.json` preloads the interface sounds in the `boot` group and the menu music as a stream in the `menu` group. It preloads the effects, the jingles, the ambience and the other tracks in the `gameplay` group, so no sound loads in the middle of a run.

## From C++

C++ code reaches the same audio through these classes:

- The class `haylen::audio::Mixer` of `haylen/audio/Mixer.hpp`, which the audio of the app owns and `engine.getService<haylen::audio::Audio>().getMixer()` returns, offers voices, buses, music, process modes, effects and positional audio. Its options are the structures `Mixer::PlayOptions` and `Mixer::MusicOptions`. C++ code names a bus by its `Mixer::BusId`, which `Mixer::createBus` returns for a new bus and `Mixer::findBus` returns for a name, and keeps it, while the constants `Mixer::kMaster`, `kMusic`, `kSfx`, `kUi` and `kAmbience` name the buses that every mixer starts with. Names of buses belong to scripts and files, so the Lua API and the settings take names, and `Mixer::getBusName` gives the name of an id. The method `Mixer::play` also takes a `std::shared_ptr<platform::AudioStream>` to play an audio stream. Code that plays through whichever mixer the app chose, the built-in one or the one of a plugin, plays through `haylen::audio::MixerClient` instead, as [the mixer for plugins of any language](#the-mixer-for-plugins-of-any-language) shows.
- The class `haylen::audio::Sound` of `haylen/audio/Sound.hpp` holds decoded or streamed sound data. The methods `Sound::decode` and `Sound::stream` make it from the `audio::Decoders` of the engine and a `std::shared_ptr<io::PackageReader>` of an encoded file, such as the one `Package::openAssetReader` returns or an `io::MemoryReader` of bytes in memory, and `Sound::fromSamples` makes it from spans of float or 16-bit samples.
- The class `haylen::audio::Waveform` of `haylen/audio/Waveform.hpp` is the waveform of a whole sound. The method `Waveform::measure` reads a sound into its columns on the thread that calls it, so a task of the task pool runs it, and `Waveform::getColumns` and `Waveform::getRange` read the lowest and the highest sample of a column or of a share of the sound.
- The effects are `audio::Filter`, `audio::Delay`, `audio::Reverb`, `audio::EarlyReflections`, `audio::Limiter`, `audio::Compressor`, `audio::Distortion`, `audio::Chorus`, `audio::Flanger`, `audio::Gain`, `audio::PitchShift`, `audio::Bitcrusher` and `audio::Analyzer`, made with `std::make_shared` and their settings structures. A chain in C++ is the list of effects in `Mixer::PlayOptions::effects`, or the effects that `Mixer::addBusEffect` adds in order. The frame thread reads an analyzer with `Analyzer::readFrequencies` and `Analyzer::readWaveform` into spans of floats.
- The class `haylen::audio::Session` of `haylen/audio/Session.hpp` holds the rules that combine the requests of the audio session, and the service `haylen.audio.Session`, which `engine.getClient<haylen::audio::SessionClient>()` returns, takes the requests of C++ code and plugins with `addRequest` and an owner, while `Mixer::setBusSession` lets a bus play without holding the session and `Mixer::setYield` makes the mixer yield.
- The structure `haylen::audio::Emitter` of `haylen/audio/Emitter.hpp` is the place of a positional voice, with its `Emitter::Space`, its position, its velocity, its direction and its `Emitter::Cone`, which `PlayOptions::emitter` and `Mixer::setEmitter` take and `Emitter::onPlane` makes for a 2D scene. The structure `haylen::audio::Spatialization` of `haylen/audio/Spatialization.hpp` holds the settings of one space, which `Mixer::setSpatialization` changes and `Spatialization::getDefault` gives.
- The class `haylen::audio::Spatializer` of `haylen/audio/Spatializer.hpp` turns the listener, an emitter, its velocity and the settings of its space into the gain, pan and pitch of a voice, a `Spatializer::Mix`. The mixer runs one for every positional voice of both spaces, the `audio::PanSpatializer` by default, and a plugin replaces it with its own through `Mixer::setSpatializer`, while `Mixer::getSpatialMix` returns what it gave a voice, with the azimuth, the elevation and the distance that a binaural voice plays from.
- The class `haylen::audio::HrtfSet` of `haylen/audio/HrtfSet.hpp` holds the impulse responses of the ears of a head. The audio plugin adds the asset type `hrtfSet`, which reads a `.hrtf` file into a `std::shared_ptr<const HrtfSet>`. Its constructor takes a sample rate and an `HrtfSet::Response` for each direction, and `HrtfSet::generate` makes the set of the average head. The method `Mixer::setHrtfSet` gives it to the binaural voices, `Mixer::setPanningModel` and `Mixer::setBusPanningModel` choose a `Mixer::PanningModel`, `PlayOptions::panningModel` chooses it for a play, and `Mixer::setHeadphones` takes the `Mixer::Headphones` that the platform reports, which the model `Auto` follows. The field `Setup::maxBinauralVoices` bounds the binaural voices of a mixer.
- The class `haylen::audio::Capture` of `haylen/audio/Capture.hpp` is a recording of the audio input that a plugin of the microphone provides as `haylen.audio.Input`. The method `Capture::open` takes the engine, a `Capture::Options` and the `core::Lifetime` of its owner, throws a `core::ContractError` with the code `unsupported` or the error of the input, such as `denied`, and the samples arrive in the `std::shared_ptr<platform::AudioStream>` of `Capture::getStream`, which `Mixer::play` plays.
- The class `haylen::audio::Tap` of `haylen/audio/Tap.hpp` is a tap on the master bus, which `Mixer::tapMaster` opens with room for a number of frames. One thread at a time reads it with `Tap::read` into a span of floats, the frame thread or a thread of a plugin, and `Tap::close` ends it on the frame thread.

The engine applies its pause through `Mixer::setProcessPaused`. The method `Mixer::deviceEventReceived` delivers device events on the frame thread, and the audio plugin turns them into the interruptions and events above. The method `Mixer::isOutputAvailable` tells whether the mix reaches an audio device. A mixer made without a device mixes on demand through `render`, which tests and offline tools use. Every mixer takes the `core::JobSystem` whose I/O pool decodes its streamed voices.

```cpp
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Filter.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/core/Engine.hpp"

void muffleMusic(haylen::core::Engine& engine) {
    auto muffle = std::make_shared<haylen::audio::Filter>(haylen::audio::Filter::Kind::Lowpass, haylen::audio::Filter::Settings{.cutoff = 600.0F});
    haylen::audio::Mixer& mixer = engine.getService<haylen::audio::Audio>().getMixer();
    mixer.addBusEffect(haylen::audio::Mixer::kMusic, muffle);
    const haylen::audio::Mixer::BusId footsteps = mixer.createBus("footsteps", haylen::audio::Mixer::kSfx);
    mixer.setBusVolume(footsteps, 0.5F);
    mixer.setSpatialization(haylen::audio::Emitter::Space::Plane, {.model = haylen::audio::Spatialization::Model::Inverse, .minDistance = 50.0F});
}
```

The class `haylen::audio::Audio` of `haylen/audio/Audio.hpp` is the audio of the app, the service `haylen.audio.Audio` that gives the mixer with `getMixer` and turns the sound in the background off and on with `setBackground`. The built-in `audio::AudioPlugin` provides it. A plugin replaces the whole audio of the app when it provides the service with a mixer of its own and the app chooses it, such as a plugin that mixes through another audio library. Then the sounds, the videos, the sounds of the themes, the Lua API and the statistics all play through the chosen mixer.

```cpp
#include <memory>
#include <string_view>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"

class StudioAudio final : public haylen::core::Plugin, public haylen::audio::Audio {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("studio-audio");
        definition.setName("Studio audio");
        definition.provide(static_cast<haylen::audio::Audio&>(*this));
    }

    void start(haylen::core::Engine& engine) override {
        mixer = std::make_unique<haylen::audio::Mixer>(haylen::audio::Mixer::Setup{.sampleRate = 44100}, engine.getJobs());
    }

    void stop(haylen::core::Engine&) override {
        mixer.reset();
    }

    [[nodiscard]] haylen::audio::Mixer& getMixer() override {
        return *mixer;
    }

    void setBackground(haylen::core::Engine& engine, bool value) override {
        engine.setBackgroundAudio(value);
    }

  private:
    std::unique_ptr<haylen::audio::Mixer> mixer;
};

void addStudioAudio(haylen::core::PluginSet& set) {
    set.add(std::make_unique<StudioAudio>());
    set.choose(haylen::audio::Audio::kService, "studio-audio");
}
```

A plugin that streams the sound of the app opens a tap when it starts and reads it on its own thread.

```cpp
#include <span>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/core/Engine.hpp"

// Opens a tap that holds half a second of the mix, which the thread of the encoder reads.
std::shared_ptr<haylen::audio::Tap> openStreamTap(haylen::core::Engine& engine) {
    haylen::audio::Mixer& mixer = engine.getService<haylen::audio::Audio>().getMixer();
    return mixer.tapMaster(mixer.getSampleRate() / 2);
}

// Moves the frames that arrived into the buffer of the encoder and returns how many it moved.
std::size_t readForEncoder(haylen::audio::Tap& tap, std::vector<float>& samples) {
    samples.resize(tap.getAvailableFrames() * tap.getChannels());
    return tap.read(samples);
}
```
