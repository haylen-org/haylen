# 🔊 Audio

This guide explains how a Haylen app plays sound. It covers sounds and how they load, voices, buses, music, the game pause, effects, loudness and the speakers of the output. It also shows how an app records its own mix and how each platform shares the speaker with the system and with other apps. The [spatial audio guide](spatial.md) covers sounds that come from a place and the acoustics of places. Read it before you add sound effects, music or a volume screen to an app. The [`haylen.audio` reference](../lua-api/audio.md) lists every function, option and error.

Haylen mixes sound with the [miniaudio](https://miniaud.io) library. Every audio call runs on the frame thread and returns at once. The mixing itself runs on the audio thread of the platform, which Lua code never touches. When the app has [no audio output](#without-an-audio-output), the mixing runs on the frame thread instead. The [architecture guide](../core/architecture.md) describes the threads.

## Your first sound

This app needs no sound file, since it makes its sound itself. Make an app with `haylen app new my-game`, put this in its `source/main.lua` in the place of what is there, start it with `haylen app run my-game` and press Space or click:

```lua
local audio = require('haylen.audio')
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'ring', type = 'button', bindings = {'key:space', 'mouse:left', 'button:south'}}}})

local Bell = {}

function Bell:enter()
    local rate, samples = 44100, {}
    for index = 1, rate do
        local time = index / rate
        samples[index] = string.pack('<f', math.sin(time * 660 * 2 * math.pi) * math.exp(-time * 6) * 0.4)
    end
    self.sound = audio.newSound(table.concat(samples), {format = 'float32', sampleRate = rate, channels = 1})
end

function Bell:update()
    if input.pressed('ring') then
        audio.play(self.sound, {bus = 'ui', pitchVariation = 0.1})
    end
end

scene.push(Bell)
```

With a file, `content/audio/bell.wav` for example, the hook `enter` becomes one line, `self.sound = assets.load('audio/bell.wav')`, with `assets` from `require('haylen.assets')`. In a browser the sound starts with the first press, since browsers keep a page silent until then.

A few words come back on this page:

- A **sample** is one number of a sound wave. A sound of 44100 hertz holds 44100 of them for each second and each channel, and a **frame** of audio is one sample of every channel.
- To **decode** a sound is to turn its compressed file, such as an MP3, into samples.
- The **pitch** is how high a voice sounds, where `2` plays it twice as fast and an octave higher. The **pan** is its place between the left speaker, `-1`, and the right one, `1`.

For a first game, read [how the pieces fit](#how-the-pieces-fit), the table of [sounds](#sounds), [voices](#voices), [buses](#buses) and [music](#music). Add [spatial audio](spatial.md) once sounds have a place in the world, and read [sessions and interruptions](#sessions-and-interruptions) before you ship on phones.

## How the pieces fit

Six ideas make up the audio of an app.

- A **sound** is the audio data of a file, such as `jump.wav`. Load it once and play it many times.
- A **voice** is one playback of a sound. It has its own volume, pitch, pan, place and time, the point in the sound where it plays.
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
audio.addBusEffect('sfx', audio.newEffect('reverb', {size = 0.4, wet = 0.2}))
```

## Sounds

Sounds are assets of the type `sound` of [`haylen.assets`](../lua-api/assets.md). They load from WAV, Ogg Vorbis, Ogg Opus, MP3 and FLAC files, and from the files of every format that a [decoder of a plugin](#sound-formats-of-plugins) reads. The section [choosing a format](#choosing-a-format) says which one suits a sound. An app holds a sound in one of two ways.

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
2. The I/O pool, a set of worker threads for slow input and output, decodes that window into a ring of about one second of sound ahead of the time.
3. Once per frame, the mixer asks the I/O pool to fill every ring that has room.
4. The audio thread only takes sound from the ring. It never reads the package, decrypts or waits.

When a ring runs dry, the voice plays silence until the sound arrives. That happens only when the frame thread stalls for longer than the ring lasts. A voice that seeks fades the old place out over about 5 milliseconds, plays silence until the I/O pool decoded the sound at the new time, and fades the new place in as briefly. A voice of a sound in memory crosses from the old place to the new one at once. A looping voice goes from the end of the file to its start without a gap, because the ring already holds the start when the end plays.

Folders, zip archives and protected releases all stream. A protected release decrypts and decompresses only the chunks around the time of a voice, one at a time. So a streamed track never exists decrypted as a whole, in memory or on disk. A read that fails, such as a damaged chunk of a release, ends the voice, which the event [`audioPlaybackFailed`](../lua-api/audio.md#events) tells.

Every format streams, with two differences in MP3 files:

- MP3 encoders usually write a Xing or Info header with the length of the file. An MP3 file without one is read through once when the sound loads, since only its frames tell its length.
- MP3 seeks by decoding forward, and a seek back decodes again from the start of the file. So a voice of a long MP3 track that often seeks back reads more of the file than a voice of the other formats.

### Seeking in streamed sounds

A voice of a streamed sound seeks when the app moves its time, when it starts partway with `startAt` and each time it goes back to the start of its loop. WAV files seek straight to the frame, and FLAC files find it through their seek table or by halving the file.

An Ogg file, of Vorbis or of Opus, is a chain of pages of a few KiB. The header of each page tells how many frames the file holds up to the end of that page. Each voice keeps an index of these pages, about 16 bytes per page, which is a few KiB for each minute of music.

1. While the voice plays, it records every page it reads.
2. A seek to a part that the voice never read halves that part of the file a few times, reading one page each time, until it finds a page close to the frame. Then it reads the page headers from there.
3. Decoding starts at the last page that ends a little before the frame. Vorbis needs one packet of sound before the frame to decode it, and Opus 400 milliseconds, so the page ends at least that early.
4. The voice decodes forward only from that page and drops the frames before the frame it seeks to.

So a seek reads only a few pages, anywhere in a track of any length, and it is exact. The frames after it are the same frames that a decoding from the start of the file gives, bit for bit in Vorbis. The decoder of Opus carries a trace of all the sound before a frame, so after a seek its samples differ by about a millionth of the full scale, less than a sample of 16 bits can tell. A long track can seek back and forth as often as a player drags its progress bar.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local album = assets.load('music/album-03.ogg', 'sound', {stream = true})
local track = audio.playMusic(album)
track.time = album.duration - 20
track.time = 30
```

### Remote sounds

A remote sound streams from a server, such as a podcast, the tracks of a music service or a radio station. The function [`audio.openSoundAsync(address, options)`](../lua-api/audio.md#audioopensoundasyncaddress-options) opens an `http` or `https` address and resolves with a streamed [`Sound`](../lua-api/audio.md#sound) that plays like any other one. It reads the WAV, Ogg Vorbis, Ogg Opus, MP3 and FLAC files that the decoders of the engine and of plugins read.

```lua
local async = require('async')
local audio = require('haylen.audio')
local events = require('haylen.events')

events.on('audioBuffering', function(event)
    print(event.voice.bus, event.buffering and 'Waiting for the network.' or 'Playing.')
end)

async.spawn(function()
    local episode, message = audio.openSoundAsync('https://example.com/podcast/episode-12.mp3', {readAhead = 20}):await()
    if not episode then
        print(message)
        return
    end

    local voice = audio.playMusic(episode)
    voice.time = 600
end)
```

The bytes travel in blocks of 64 KiB, and each block that arrived waits in a cache file in the storage of the app, which never grows past `cacheSize`. A voice decodes a block only once it arrived, so the workers of the I/O pool never wait for the network. While the bytes that a voice reads next travel, the voice plays silence, and the event `audioBuffering` tells the app that it waits and then that it plays again, so a player shows a spinner. The read-ahead keeps the seconds of `readAhead` past the time of every voice on their way, from the bitrate of the file.

How the sound behaves depends on what the server answers:

- A server that answers ranges, as file servers and every common content delivery network do, gives a sound that seeks anywhere. A seek inside the cache plays at once, and a seek outside it asks the server only for the blocks it needs, so a long episode never downloads whole.
- A server that answers ranges with the whole file still plays, as long as the file fits the cache, since the file then arrives once from its start and seeks inside the cache. A larger file rejects the promise with a sentence that says to raise the cache or to serve ranges.
- A live source tells no length, such as a radio station. It becomes a sound whose `seekable` is `false`, with a `frameCount` of `0`, whose voices play forward from where the source is and take no `time`, no `startAt` and no loop region. Each voice opens a connection of its own, and a voice that loops opens the source again when it ends.

A range that fails, or whose server sends nothing for `timeout` seconds, is asked for again after a pause that grows from a quarter of a second to four seconds, so a voice waits through a network that drops, such as a phone in a tunnel, and plays on once it returns. A file that changed on its server while it plays, a whole file whose connection ends early and a live source whose connection breaks end the voice that reads them. The event `audioPlaybackFailed` then tells the app which voice ended early and why, so a player opens the address again or goes on with the next track, and the app itself goes on. The files of the network open only from a worker, so a load of an `http` or `https` address on the frame thread fails with a sentence that names the asynchronous function, and `assets.loadAsync` loads any asset, such as a picture, from an address the same way.

A page plays remote sounds the same way. Its blocks arrive through `fetch` with the header `Range`, and its cache lives in the database of the page that keeps the user data of its `storageNamespace`, so two projects of a web editor never share one. A page runs every job on its one thread, so no read there waits for its bytes. A read of bytes that have not arrived stops at once, and the work runs again once they arrived: the opening of a sound, and a voice that seeks to bytes the cache lacks, which opens its stream again and moves to its time. An MP3 file without a table of its frames seeks by decoding from its start, so on a page such a seek waits until every byte up to the time arrived. A server of another origin than the page must allow the page through CORS and expose the header `Content-Range` with `Access-Control-Expose-Headers`, without which the page cannot read the size of the file. An asynchronous load of an `http` or `https` address, such as `assets.loadAsync` or a preload group, works on a page as well, since it opens the file again until its server answered and reads on from where it stopped once more bytes arrived, while a load that returns the asset at once fails there with a sentence that names `loadAsync`.

Some audio stays with the media player of the platform, which a plugin brings: AAC in MP4 files, streams of HLS and DASH, and media protected by digital rights management, whose keys only the player of the system holds.

A remote sound plays on in the background like every sound, in an app that declares that it plays there, as [playing in the background](#playing-in-the-background) describes. The voice goes on when the window of the app goes away, such as the scene of an iPhone that the person closed while a station plays.

### Sounds of the storage

A sound that the app keeps in its [storage](../core/storage.md#files-as-assets), such as a podcast that the person downloaded, loads by its address and streams like a sound of the package:

```lua
local assets = require('haylen.assets')
local async = require('async')
local audio = require('haylen.audio')

async.spawn(function()
    local episode, message = assets.loadAsync('storage://podcasts/12.mp3', 'sound', {stream = true}):await()
    if episode then
        audio.play(episode, {bus = 'music'})
    else
        print('The episode does not play: ' .. message)
    end
end)
```

Load a long file this way and not with `audio.newSound`. The function `audio.newSound` takes bytes, so the app would first read the whole file into the memory of Lua, and it opens the sound on the frame thread, which waits meanwhile. The address opens the file on a worker thread and keeps only the window and the ring of each voice, whatever the length of the file.

The voice plays the file that it opened. When the app writes the file again or removes it, the voice still plays the old one to its end. Code that cuts the file in place, without the module `haylen.storage`, ends the voice with an engine error that names the file.

### Sounds made at run time

A sound can also come from bytes in memory, such as a recording that a plugin returns, or audio that the app downloaded or made itself. The function [`audio.newSound(bytes, options)`](../lua-api/audio.md#audionewsoundbytes-options) decodes the bytes of a WAV, Ogg Vorbis, Ogg Opus, MP3 or FLAC file, or streams them with `stream = true`. It also takes raw samples, as 32-bit floats or 16-bit integers, with their sample rate and channels.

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
- The voice reads the ring on the audio thread. It turns the samples into floats, [resamples](#pitch-and-resampling) them to the rate of the mixer and spreads them over its channels.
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

### Choosing a format

Every format decodes to the same 32-bit floats, so the choice is about size, the work of the processor and quality.

| Format | Use it for |
| --- | --- |
| WAV | Very short effects, whose size does not matter, and sounds that must stay exact. |
| FLAC | Sounds that must stay exact in about half the size of a WAV file. |
| Ogg Vorbis | Music, ambience and effects of any app. It is the lightest to decode. |
| Ogg Opus | Apps whose download matters, such as games on the web and on phones, and speech. It keeps about as much of the sound at 96 kbit/s as Vorbis at 128 kbit/s, and speech stays clear at 24 kbit/s. |
| MP3 | Music that comes as MP3 already. It does not always loop without a seam. |

These numbers compare the two Ogg formats with one minute of the same stereo music at 48000 Hz, decoded on one core of an Apple M-series Mac:

| Bitrate | Size of Opus | Size of Vorbis | Decoding of Opus | Decoding of Vorbis |
| --- | --- | --- | --- | --- |
| 64 kbit/s | 489 KB | 492 KB | 80 ms | 49 ms |
| 96 kbit/s | 729 KB | 733 KB | 98 ms | 58 ms |
| 128 kbit/s | 972 KB | 976 KB | 119 ms | 65 ms |

So a minute of music in Opus at 96 kbit/s takes a quarter less room than in Vorbis at 128 kbit/s, and a voice that streams it takes about 0.16 percent of that core instead of 0.11 percent. The decoder adds about 200 KB to the program of the app, and that of Vorbis about 70 KB. An app that uses only one of them removes the other in the `engine.remove` of its `haylen.json`:

```json
{
    "engine": {"remove": ["haylen.audio.vorbis"]}
}
```

An Opus file ends with `.opus`, and it always plays at 48000 Hz, whatever the rate of the recording. The engine plays mono, stereo and every layout of speakers up to 7.1, and it applies the gain that the header of the file names. It refuses a file with a damaged page, and a file of a sound field, which names no speakers. A file that holds several sounds one after another, as some programs join them, plays the first one.

### Sound formats of plugins

The engine reads every sound file through the decoders of the audio plugin, the class `haylen::audio::Decoders` of `haylen/audio/Decoders.hpp`, which C++ finds as the service `haylen.audio.SoundDecoders` and plugins of any language reach as the registry `haylen.audio.Decoders` of the contract. The [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) `haylen.audio.vorbis`, `haylen.audio.opus` and `haylen.audio.miniaudio` add the decoders of the engine, one of Ogg Vorbis, one of Ogg Opus and one of WAV, FLAC and MP3, so an app whose sounds are all of a format of a plugin removes them in `engine.remove` and ships without their code. A decoder picks the files it reads by their first bytes, never by their names, so a file with the wrong extension still plays.

A C++ plugin adds a format, such as the modules of a music tracker, or reads a format of the engine in its own way, with a `haylen::audio::Decoder` of `haylen/audio/Decoder.hpp`:

- The method `getExtensions` names the extensions of the files of the format, such as `.xm`.
- The method `recognizes` reads the first bytes of a file through its `io::PackageReader` and tells whether the file belongs to the format.
- The method `open` opens a file and returns a `Decoder::Stream`, which tells the channels, the sample rate and the length of the file, decodes frames as 32-bit floats and seeks to a frame. It reads the file in ranges, so the same stream serves decoded sounds and streamed ones. Worker threads call it, so a decoder keeps no state of a file outside its streams.

The method `Decoders::add` adds the decoder with an owner, and the decoder answers before the decoders of the engine until its owner ends. The method `assets::Manager::addExtensions` makes the files of its extensions load as the type `sound` when a load names no type, which [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) does from Lua.

<!-- example
struct ModuleDecoder : haylen::audio::Decoder {
    std::span<const std::string_view> getExtensions() const noexcept override;
    bool recognizes(haylen::io::PackageReader& reader) const override;
    std::unique_ptr<Stream> open(std::shared_ptr<haylen::io::PackageReader> reader) const override;
};
struct ModulePlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/Engine.hpp"

void ModulePlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::audio::Decoders>().add(std::make_shared<ModuleDecoder>(), getLifetime());
    engine.getAssets().addExtensions("sound", {".xm"}, getLifetime());
}
```

### The mixer for plugins of any language

The audio plugin provides the mixer, the decoders, the sounds and the effects of the engine to plugins of any language through the [plugin contract](../tools/contract.md), whose description is `engine/contract/audio.json`. The service `haylen.audio.Mixer` does everything that the C++ mixer does: it plays sounds and music, changes voices, buses, limits, the listener and the spatialization, adds effects, puts a spatializer and a head for binaural sound in place, reads the route, the format and the state of the output and opens taps of the mix. The registry `haylen.audio.Decoders` adds the decoders of plugins under an owner and opens files through every decoder. The mixer plays through the audio that the app chose, so an app that replaces the audio of the engine keeps plugins playing through its mixer.

A plugin of any language hands the mixer objects of its own:

- A `haylen.audio.Sound` tells its format and opens a `haylen.audio.SoundStream`, which fills a data view with frames of 32-bit floats and seeks to a frame. The mixer plays it as a [streamed sound](#streamed-sounds), so worker threads read its streams ahead of the playback. The mixer keeps one sound of the engine for each object, so a limit, a second play and a removal find it again.
- A `haylen.audio.Effect` prepares for the format of the mix and processes blocks of at most 1024 frames on the audio thread. A block that it answers with another size plays as silence, and the frame thread reports it as an error of the engine.
- A `haylen.audio.Spatializer` gives each positional voice its gain, pan, pitch and filter. It lasts until its owner ends, and the voices then go back to the spatializer of the engine.
- A `haylen.audio.Decoder` names its extensions, recognizes its files by their first bytes and opens them as streams.
- A live `haylen.audio.SoundStream`, such as the voice of a call or the output of a synthesizer, plays through `playStream`. A live stream never ends by itself and never seeks. A read that returns fewer frames than it was asked for means that the rest has not arrived yet, so the voice plays silence and reads again. The mixer moves what the stream holds into memory that the audio thread reads in every frame, about a fifth of a second ahead, and releases the stream once its voice ends.

The sounds, the audio streams and the effects that the engine lends, such as the ones that a script holds, come back to the mixer as they are, so they cross the contract without a copy. The C++ layer of the contract wraps every object, so a C++ plugin reaches the mixer through `haylen::audio::MixerClient`, which `engine.findClient` returns and which is not present in an app without audio:

<!-- example
#include "haylen/audio/SoundProvider.hpp"
extern haylen::audio::SoundProvider& synth;
extern haylen::audio::Sound chimeSound;
extern std::shared_ptr<haylen::platform::AudioStream> callStream;
extern HaylenHandle voice;
extern HaylenHandle callVoice;
struct SynthPlugin {
    void play(haylen::core::Engine& engine);
};
-->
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

The options of the contract are plain structs, so a plugin fills every value it needs, such as the volume and the pitch, which play nothing at 0. The function `MixerValues::makePlayOptions` fills them with the defaults of the C++ mixer for a bus, and `MixerValues::findBus` answers nothing for a name without a bus, where `findBus` of the client fails with `notFound`. A `SoundObject` lends a `haylen::audio::Sound` to the mixer while it lives, an `EffectObject` lends a `std::shared_ptr<haylen::audio::Effect>`, whose `take` hands the lent object to a call that keeps the effect, such as `addEffect`, and `LiveStream::lend` lends a `std::shared_ptr<haylen::platform::AudioStream>`, which plays as it is. The functions `SoundObject::find` and `EffectObject::find` give back the sound or the effect of the engine behind an object that the mixer hands out, such as the music that `getMusic` returns or the effects that `listEffects` and `listBusEffects` write, and a `HrtfSet` keeps the `.hrtf` file of its responses in `getFile`, which `setHrtfSet` takes and `getHrtfSet` answers. The parts of the engine outside the audio play through the client the same way: the listeners and the sounds of nodes, the 3D sound occlusion, the sound of videos, the sounds of the UI and the statistics of the debug tools, so they follow a mixer that a plugin provides. A bus is the handle that `addBus` or `findBus` returns, which a call answers with `stale` once the bus left, and a voice is the same number that `haylen.audio` gives scripts. Everything that `haylen.audio` does with the mixer goes through `haylen.audio.Mixer` too: the plays, the voices, the buses and their effects, the listener, the spatialization, the head, the taps, the zones and the state of the output, so a plugin that provides the mixer hears every call of a script and answers every question.

### Sound files from plugins

A plugin plays a sound file of the app as scripts do, as an asset of the type `sound`. The service `haylen.assets.Assets` loads it, with `stream` in its options for a [streamed sound](#streamed-sounds), and `getValue` answers the sound as an object of the registered type `Sound`. The service `haylen.audio.Sounds` turns that object into the one that `play` and `playMusic` of the mixer take:

```c
static HaylenResult playChime(const JinglesState* state, HaylenHandle chime, const HaylenAudioMixerPlayOptions* options, HaylenHandle* voice, HaylenError* error) {
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenAudioSoundsTable* sounds = (const HaylenAudioSoundsTable*)state->sounds.table;
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;

    // The call "assets->load" of the type "sound" returned the handle "chime".
    HaylenInstance value;
    HaylenObject sound;
    HaylenResult result = assets->getValue(state->assets.self, chime, &value, error);
    if (result == HAYLEN_RESULT_OK) {
        result = sounds->fromInstance(state->sounds.self, value, &sound, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = mixer->play(state->mixer.self, sound, options, voice, error);
    ((const HaylenAudioSoundTable*)sound.table)->release(sound.self);
    return result;
}
```

The mixer keeps what the voice plays, so the plugin releases its object at once, and keeps the handle of the asset for as long as it plays the sound often. A file that is no asset, such as one that the plugin downloaded, becomes a sound with `Sounds.open`, decoded or streamed. The call `getInstance` answers a sound as an object of the type `Sound`, so an [asset type of a plugin](../content/loading.md#objects-of-the-engine-from-a-plugin), such as one of a bank of sounds, hands out sounds that every script and every part of the engine plays.

### Effects of the engine from plugins

A plugin does not have to write its own reverb. The service `haylen.audio.Effects` makes every [effect](#effects) of the engine by the name of its kind, with the names and the ranges of [`audio.newEffect`](../lua-api/audio.md#audioneweffectkind-options). The call `create` answers a handle, and `share` lends the effect as the object that `addEffect` and `addBusEffect` of the mixer take. This plugin of C muffles the music:

```c
static HaylenResult muffleMusic(MuffleState* state, HaylenHandle music, HaylenError* error) {
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)state->effects.table;
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    const HaylenString key = {"cutoff", 6};
    const HaylenVariant cutoff = {.kind = HAYLEN_VARIANT_NUMBER, .value.number = 800.0};
    const HaylenAudioEffectsOptions options = {
        .header.type = HAYLEN_AUDIO_EFFECTS_OPTIONS_TYPE,
        .kind = {"lowpass", 7},
        .values = {.kind = HAYLEN_VARIANT_MAP, .value.map = {.keys = &key, .values = &cutoff, .count = 1}},
    };

    HaylenObject lowpass;
    HaylenResult result = effects->create(state->effects.self, state->owner, &options, &state->lowpass, error);
    if (result == HAYLEN_RESULT_OK) {
        result = effects->share(state->effects.self, state->lowpass, &lowpass, error);
    }

    return result == HAYLEN_RESULT_OK ? mixer->addBusEffect(state->mixer.self, music, lowpass, error) : result;
}
```

The handle stays with the plugin and changes the effect while it plays. The call `getInstance` answers the effect as an object of its [registered type](../core/types.md), such as `FilterEffect` or `Reverb`, so `haylen.core.Types` reads and writes its options by name, and `haylen.tweens.Tweens` animates them, such as the `cutoff` that opens when a menu closes. What an effect measures reads the same way, such as the `reduction` of a `Limiter`. The calls `readFrequencies` and `readWaveform` write the [measures](#measuring-the-sound) of an `analyzer` into memory of the plugin. An effect that another part of the app added, such as the limiter of the bus `master`, comes from `listBusEffects` of the mixer, and `fromObject` answers a handle of it. The end of the owner releases the handle alone, so the effect goes on in the bus until `removeBusEffect` takes it off.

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
- A paused voice keeps its time and still counts as active. A stopped voice stops counting as active at once, even while it fades out.
- Volumes, pitches, pans and places must be finite numbers, and pitches must be above `0`. So a stray `0 / 0` raises an error at once, instead of silencing a bus and its effects for good. The samples of a sound must be finite numbers too. A file or raw samples with another sample do not load, a streamed voice ends where it reaches one, and a push into an audio stream raises an error.
- The engine releases the voices that ended once per frame. Until then, `audio.voiceCount()` still counts them.
- Every stop, pause and steal fades over at least 5 milliseconds, the constant `Mixer::kDeclickSeconds`. Cutting a sound in the middle of a wave would click. A voice that resumes fades in over the same short ramp. The thread that mixes runs these fades, so a stop that comes while a block is being mixed fades too.
- The volume and the pan of a voice glide to a new value over 10 milliseconds, so a tween that moves them once in a frame leaves no steps in the sound. A voice that was silent takes them at once, so the start of a sound is never softened.

### Pitch and resampling

The mix runs at 48000 frames a second. A voice whose sound has another rate, or a pitch other than `1`, plays through a resampler. It weighs the 16 frames around each place of the sound, 8 on each side. So a tone of 15000 hertz in a file of 44100 keeps its level, and the image of it that the change of rate makes lies 75 decibels under it, where nobody hears it. A higher pitch cuts what lies above the range of the mix, in place of folding it back as a metallic tone. A sound of 48000 hertz at the pitch `1` plays its samples as they are.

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

The volume of a voice is multiplied by the volume of its bus and of every bus above it. So one call changes a whole group of sounds, which is what a volume slider needs. A bus also has a mute that keeps its volume, a [process mode](#pause-and-process-modes) that its voices inherit, and a chain of [effects](#effects) that processes everything it mixes. Add buses of your own with `audio.addBus(name, options)`, such as `footsteps` under `sfx` or `voices` under `master`. A bus lives until `audio.removeBus(name)` or the end of its `owner`, such as the scene that adds it, and one without an owner lives as long as the app. What still plays on a bus that leaves goes on in its parent, so stop first what should not go on. The [reference](../lua-api/audio.md#buses) lists every bus function.

```lua
local audio = require('haylen.audio')

audio.addBus('footsteps', {parent = 'sfx'})
audio.setBusVolume('music', 0.5)
audio.setBusMuted('ui', true)

-- Fades the whole mix out over a second and a half.
audio.setBusVolume('master', 0, {fade = 1.5})
```

A volume without a fade and a mute glide over 10 milliseconds, so a slider never crackles. A bus that plays nothing takes them at once. A bus never cuts the peaks of what it mixes, at any volume, so the [limiter](#loudness-and-latency) on `master` always hears the whole wave.

The module [`haylen.preferences`](../lua-api/preferences.md) saves the volume and the mute of every bus. The function `preferences.capture()` stores them in the groups `haylen.audio.volume` and `haylen.audio.muted`, under the name of each bus, such as `haylen.audio.volume.music`. A bus whose name holds a dot keeps its own entry in the group too. The function `preferences.apply()` restores them. A bus that the app adds later, such as one of a scene, takes its stored volume and mute as it is added.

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
music:play()
```

- The function `audio.playMusic` returns the `Voice` of the track, which controls it like any voice. So `music:pause()` and `music:play()` pause the music alone, and its `volume`, `music:addEffect` and `music:stop` reach the track.
- A call for the track that already plays keeps it going on the same voice, paused or not, and only changes its volume. So a scene can call `playMusic` in its `enter` hook, and the music never restarts when the player comes back to the scene.
- A paused track that the next one replaces stops without sounding again, and the next track plays.
- A track that cannot play raises an error and leaves the current track playing.
- The function `audio.stopMusic({fadeOut = 0.5})` fades the track out over that many seconds, over 1 second by default, and a `fadeOut` of `0` stops it at once.
- The function `audio.music()` returns the sound that plays or is paused, or `nil`. A track stopped through its voice counts as over.
- The music voice is the last one that the voice limit stops.

### Intro loops

Many tracks start with an intro and then repeat a loop. Keep both in one file and give the loop points in seconds with `loopStart` and `loopEnd`. The voice plays from its start to `loopEnd` once, then repeats from `loopStart`. The jump is exact to the sample, without a gap, also for streamed tracks, which decode the start of the loop right after its end. Ogg Vorbis, Ogg Opus and WAV loop without a seam. An Opus file holds extra frames before its sound and after it, and its header and its last page tell how many, so the engine plays exactly the frames that were encoded. MP3 encoders pad the start and the end of a file, and the decoder cannot always trim that padding. So use the other formats for loops that must be seamless.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local battle = assets.load('music/battle.ogg', 'sound', {stream = true})
audio.playMusic(battle, {loopStart = 8.0, loopEnd = 72.0})
```

## Pause and process modes

The game pause of `haylen.setPaused` reaches sounds through process modes, the same modes that scenes, timers and tweens use, as the [lifecycle guide](../core/lifecycle.md#pause-and-process-modes) explains. A voice plays only while its process mode runs in the current pause state. A voice that the pause stops keeps its time and still counts as active. It plays on from where it stopped when the pause ends.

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
| `'allpass'` | Keeps every volume and turns the phase around the cutoff. | A swirling sound, once it is mixed with the dry sound and its cutoff moves. |
| `'peak'` | Lifts or cuts a band around the cutoff by `gain` decibels. | One band of an equalizer. |
| `'lowShelf'`, `'highShelf'` | Lifts or cuts everything below or above the cutoff by `gain` decibels. | The bass and treble of an equalizer. |
| `'delay'` | Repeats the sound after `time` seconds, each repeat softer than the one before. | Echoes of a canyon, or a short slapback. |
| `'reverb'` | Places the sound in a space, from a small room to a large hall. | Caves, halls and corridors. |
| `'earlyReflections'` | Plays the first echoes of the walls of a room. | A small room, a garage or a stone hall, as [early reflections](spatial.md#early-reflections) explains. |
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
audio.addBusEffect('sfx', audio.newEffect('reverb', {size = 0.85, damping = 0.3, wet = 0.4}))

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

Many loud sounds at once add up past full scale and crackle. So the engine puts a [limiter](../lua-api/audio.md#limiter) on the `master` bus of every app. It keeps every sample 1 decibel under full scale and recovers over `0.1` seconds after a peak. Set the key `audio.limiter` of `haylen.json` to `false` to leave it out. The function `audio.newEffect('limiter', options)` makes more limiters for any bus or voice.

Latency is the time from a tap to its sound. The key `audio.latency` of `haylen.json` trades it for power with `'low'`, `'balanced'` or `'powerSaving'`, and `audio.outputLatency()` tells the seconds that the device buffers.

```json
{
    "name": "Drum Pad",
    "identifier": "com.haylen.app.drums",
    "audio": {"latency": "low", "limiter": true}
}
```

An output that runs keeps the processor and the audio hardware awake, also while it plays silence. So the output rests once the app played nothing for 10 seconds, a paused voice included, and the battery of an app that is quiet lasts longer. The app notices nothing: `audio.outputState()` stays `'running'` and every voice keeps its place. The next voice starts the output again and plays from its first frame. Starting takes the system a moment, so the first press of a key, a button or a finger already starts the output, and the click that answers it comes in time. A sound that nothing announces, such as an alarm after a quiet minute, waits for that moment. An app that cannot wait sets `audio.latency` to `'low'`, whose output never rests. The output also goes on while a [tap](#recording-the-mix) is open, and the output of a page always does, since a browser starts sound again only inside an input of the person.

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

A positional voice on a layout of more than two channels plays from the two speakers around its direction, with the same loudness wherever it stands. A voice in the world spreads over every speaker as it comes within the pan distance or rises right above the listener, and a voice on the plane of a 2D scene stays between the front speakers. On stereo a positional voice pans as a balance, as the [positional audio](spatial.md#positional-audio) section explains. The function [`audio.channelLayout`](../lua-api/audio.md#audiochannellayout) tells the speakers of the mix.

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

The mix takes the layout once the output opens, which happens on a thread of its own. Until then it mixes in stereo, and when the output opens with other speakers, or the route of the output moves to other speakers, the mix builds itself again in the new layout between two frames. Every voice goes on from its place with its effects, fades in progress land on their end, the tails of finished voices end, and the open [taps](../lua-api/audio.md#audioopentapoptions) close, since the mix no longer has their channels.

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
local call = audio.addSessionRequest({category = 'playback', record = true, voice = true, yield = 'duck'}, {owner = self})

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
| The web | The type of `navigator.audioSession` in a browser that has it, which is Safari from version 16.4: `ambient`, `transient-solo` for `soloAmbient`, `playback`, or `play-and-record` while a request records. So a web app on an iPhone follows the silent switch as a native one does, and a `'playback'` session sounds with the switch on and goes on while the page is in the background or behind the lock screen. The browser has no voice mode, and its `playback` always silences other apps, also with `mixWithOthers`. An inactive session plays as `ambient`. The page takes the session only where the permissions policy allows it `microphone`, so a frame around the app needs `allow="microphone"`, and the console says when the browser did not take it. In every other browser the session sets nothing. |
| macOS, Windows and Linux | Nothing, since these systems have no audio session, so the session of the engine only tells scripts and plugins what the requests ask for and makes the mixer yield. |

A system that refuses the session, such as a session that records on a device without a microphone, leaves the app with the session it had, and the log says why.

### Interruptions

The system can take the audio away, for a phone call, an alarm, Siri or another app. An interruption goes through these steps:

1. The engine stops the output and pauses every voice, for a reason of its own. A voice that starts while the interruption lasts, music included, [plays unheard](#playing-on-without-sound) and ends in its time.
2. It publishes the event `audioInterrupted`, and `audio.interrupted()` returns `true` until the interruption ends.
3. When the interruption ends, the engine applies the audio session again, which makes it active again on iOS, and opens the audio device again.
4. The engine starts the output again unless the app is in the background and does not play there, resumes the voices and publishes `audioResumed`.

On the web, the audio session of the browser tells the interruptions, such as a phone call or another tab that takes the speakers. A page in the background or behind the lock screen is no interruption, so the app hears its background events alone, as on an iPhone. Safari may never tell the end of an interruption. The sound then comes back when the page becomes active again, or at the next tap, click or key, unless the call still lasts.

An interruption that ends while the app is in the background ends at once in an app that [plays there](#playing-in-the-background), so the music of a player goes on after a phone call while the person uses another app. In any other app that is not active it waits until the app is active again, because iOS gives the audio back to such an app only then. When the system still refuses the audio at that moment, the interruption ends all the same. The app then goes on [without an audio output](#without-an-audio-output) until the system gives the audio back.

Some interruptions never end by themselves. On Android, music that the person starts in another app takes the audio focus for good. The system never gives it back by itself, so the app stays without sound until it comes back from the background or asks for the sound. Closing the notification shade is neither, so the music that the person started there goes on over the game. iOS does not always tell the end of an interruption, and the sound then comes back once the app becomes active again. A person who presses play, in the app or in the controls of the system, wants the sound now, so the app [asks for it back](#asking-for-the-sound).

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
- The platform reports what the device cannot see, which the engine publishes as `audioFocusChanged`, such as the audio focus of Android. The audio of the engine follows it, and an app listens to `audioInterrupted` and `audioResumed` instead.

On Android the activity reports the audio focus that way. A loss of focus, lasting or short, begins an interruption. A gain of focus ends it, including the focus that the activity asks for again when it comes back to the foreground, and a session that mixes again lets go of the focus and ends the interruption, since the app then plays along with the app that took it. A short loss that lets the app duck does not interrupt the audio, since the system lowers its volume instead. When the device and the platform report the same interruption, the engine pauses and resumes once and publishes each event once. C++ hosts report device events of their own with `Mixer::reportDeviceEvent`, from any thread.

### Playing on without sound

An interruption takes the sound alone. The app keeps its state and goes on, so a game stays playable while the person listens to music of another app. Its voices follow two rules:

- A voice that plays when the interruption begins pauses, and goes on from its place at the end. One that `voice:pause()` paused stays paused afterwards.
- A voice that starts while the interruption lasts plays unheard. Its [`time`](../lua-api/audio.md#voicetime) runs, `voice.active` turns `false` once it ended, and code that waits for its end goes on. Its time stands still only while the app [halts](../core/lifecycle.md#halting-the-app), as in the background. So an effect of the game is over when the sound comes back, and a song that loops is heard from where it would be by then.

Show that the sound is off, and let the person bring it back:

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Game = {}

function Game:enter()
    self.gui = ui.mount(ui.button{
        id = 'sound',
        text = 'Turn the sound on',
        visible = audio.interrupted(),
        onClick = function() self:takeSound() end,
    }, {owner = self})

    events.on('audioInterrupted', function() self.gui:set('sound', {visible = true}) end, {owner = self})
    events.on('audioResumed', function() self.gui:set('sound', {visible = false}) end, {owner = self})
end

function Game:takeSound()
    haylen.spawn(function()
        local _, message = audio.endInterruptionAsync({owner = self}):await()
        if message then
            ui.showMessage{style = 'toast', text = message}
        end
    end, {owner = self})
end

scene.push(Game)
```

Code that waits for the end of a voice that was playing, such as a line of a character, would wait for as long as the other app keeps the sound. Stop the line in `audioInterrupted`, so the story goes on, and show its text:

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')
local timer = require('haylen.timer')

local Story = {}

function Story.say(path, text)
    print(text)
    Story.line = audio.play(assets.load(path), {bus = 'voice'})
    while Story.line.active do
        timer.waitAsync(0.1):await()
    end
end

events.on('audioInterrupted', function()
    if Story.line then
        Story.line:stop()
    end
end)

audio.addBus('voice')
haylen.spawn(function()
    Story.say('voices/guard-1.ogg', 'Who goes there?')
    Story.say('voices/guard-2.ogg', 'Only the wind again.')
end)
```

A game that should wait instead, such as for a call, pauses itself in `audioInterrupted`, as the example above does.

### Asking for the sound

The function `audio.endInterruptionAsync()` asks the system for the sound that an interruption took. Call it when the person asks to hear the app, such as at the play button of a player or at the play of the lock screen, the headphones or the car. It also works while the app plays in the background. An app that plays for the person, such as a music player, calls it at every press of play, since a song that it starts without the call while another app keeps the sound plays unheard. The promise resolves once the system gave the sound: the interruption is over, the voices play on and `audioResumed` was published. It rejects with the code `denied` while the system keeps the sound, such as during a phone call, and the interruption goes on as before. It resolves at once when nothing interrupts the app, so a player calls it at every play without a check.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')

local Player = {}

function Player.start(song)
    Player.voice = audio.playMusic(song)
    Player.play()
end

-- The play button of the app and the play of the controls of the system both come here. A song waits while another app has the sound, since it would play unheard.
function Player.play()
    Player.waiting = audio.interrupted()
    if Player.waiting then
        Player.voice:pause()
        Player.askForSound()
    else
        Player.voice:play()
    end
end

function Player.pause()
    Player.waiting = false
    Player.voice:pause()
end

events.on('audioResumed', function()
    if Player.waiting then
        Player.play()
    end
end)

function Player.askForSound()
    haylen.spawn(function()
        local _, message, failure = audio.endInterruptionAsync({owner = Player}):await()
        if failure and failure.code == 'denied' then
            print('The music waits for the end of the call.', message)
        end
    end)
end
```

The engine never asks by itself, since a game that starts a sound during a call must not take the sound from the call. For the same reason an app does not ask in `audioInterrupted`: two players that do so would take the sound from each other for ever.

| Platform | How the system answers |
| --- | --- |
| iOS, iPadOS, tvOS, visionOS and Mac Catalyst | The engine makes the audio session active again. The system refuses while a call keeps the sound. |
| Android | The engine asks for the audio focus again. The system refuses during a call, and the engine refuses for an app in the background that does not [play there](#playing-in-the-background). A session that mixes needs no focus, so it gets the sound at once. |
| The web | The page resumes its audio. The call answers `denied` when the browser did not give the sound back within two seconds, since a browser does not tell that it refuses. |
| macOS, Windows and Linux | These systems never interrupt an app, so the promise resolves at once. |

While an interruption lasts, the session of `haylen.json` stays as it was when the interruption began, also in an app that pauses its own voices on `audioInterrupted`. A session that let go of the sound would end the interruption on Android, and the app would take the sound back from the other app at `audioResumed`. The owner of an `audio.addSessionRequest` follows the same rule: keep the request until the interruption ends, or until the person stops the playback.

In C++, the service `haylen.audio.Session` of the plugin contract holds the same call, `audio::SessionClient::endInterruption`, whose callback hears a `platform::SystemAnswer`. A plugin of any language calls it through the contract. A platform answers through the function `endInterruption` of its `haylen.platform.AudioSession`.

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

### Loading while the app is away

An app that plays in the background also finishes the loads that it asks for there, such as the next track of a player or the first sound of an app that a car starts without its window. The promise of `assets.loadAsync` settles as it does on the screen, with any `halt` of the lifecycle options. Textures, fonts and models finish as well, and the GPU takes their contents with the first frame that draws once the app comes back. An app that does not play in the background, or that turned it off with `audio.setBackground(false)`, stands still: its loads wait and finish when it comes back. The loads of an [embedded app](../platform/embedded-apps.md) wait too, until the app around it comes back.

```lua
local assets = require('haylen.assets')
local async = require('async')
local audio = require('haylen.audio')
local events = require('haylen.events')

-- The plugin of the car asks for a track, whether or not the window of the app ever opened.
events.on('car-player.trackRequested', function(event)
    async.spawn(function()
        audio.playMusic(assets.loadAsync(event.path, 'sound', {stream = true}):await())
    end)
end)
```

### The browser

On the web, the engine plays through an audio output of its own, which is the only output that miniaudio has there. It works like this:

- The mixer runs on the thread of the module like the rest of the app, the page or the worker of the Worker mode, and mixes blocks of 256 frames.
- The mixer posts the blocks over the message port of an `AudioWorkletNode`.
- Its processor, the file `haylen-audio-worklet.js` next to the runtime script, keeps them in a small ring and plays them on the audio thread of the browser.
- The processor answers with the frames it played, so the page mixes new blocks until 50 ms of sound wait ahead of the output again.
- A frame that takes longer than that keeps the mixer from its work, so the sound stops for a moment once. The queue then grows until it outlasts the longest frame of the last 10 to 20 seconds, up to 200 ms, so the next frame of that length does not reach the sound. It shrinks back once the frames are short again, since every sound plays later by the length of the queue. A pause beyond 200 ms, such as a scene that loads on the frame thread, leaves the queue as it is.

So keep the frames of a web app below 50 ms, and its sound never stops and stays close to the action. The page keeps one `AudioContext` for each sample rate from the first output on, and loads the processor into it once. An app that runs again in the same page, such as after a restart or a run of an editor, plays on that context, which the player already unlocked. A context whose outputs all stopped waits suspended, the processor of an output that closed ends, and one change of the state of a context runs at a time, since WebKit refuses a suspend while a resume is under way. Only a tap, a click or a key resumes a context whatever waits: Safari holds back a resume from outside of an input until one comes from inside, such as the one that an app asks for as it starts after the player tapped the page during its download. The contexts close only when the page disposes of the runtime, as [the editor contract](../tools/build.md#ending-the-runtime) describes. The output needs no `SharedArrayBuffer`, no COOP or COEP headers and no WebAssembly threads. Browsers offer `AudioWorklet` only to pages served over `https` or from `localhost`. On any other page, such as one served over plain `http` from the network address of a computer, the app runs [without an audio output](#without-an-audio-output). The console says why. The `audio` entry of [`onStats`](../tools/build.md#runtime-api) reports whether the output is available, its state, the sound waiting in it and the render quanta it played without samples.

Browsers keep audio silent until the player interacts with the page. The runtime resumes the output at every tap, click or key while the app plays in the foreground. This also brings the sound back after Safari on iOS suspends it for an interruption. Until the unlock, the output fills its queue and then asks for no more blocks. So voices that started earlier, such as the menu music, begin when the player first clicks or taps. The engine adds no unlock screen of its own. A web app whose first screen matters for sound should wait for a click, as a title screen with a start button does.

## Recording the microphone

The microphone of the device is an optional capability, so a plugin of the microphone brings it, with its permission, and provides the audio input `haylen.audio.Input`. The engine records through whichever plugin provides it, so the code of the app stays the same on every platform. [`audio.openInput`](../lua-api/audio.md#audioopeninputoptions) opens a recording, whose samples arrive in an [`AudioStream`](../lua-api/audio.md#audiostream) that the app reads, measures or plays.

```lua
local audio = require('haylen.audio')

-- The plugin of the microphone asks for its permission first, through its own Lua API.
local input = audio.openInput({processing = 'voice', owner = self})
print(input.sampleRate, input.channels)

-- The app hears itself, as a voice chat that checks the microphone does.
input.stream:play({bus = 'ui'})
```

- **The session.** While a recording is open, the [audio session](#the-audio-session) records, and a recording that processes the voice holds the session alone as a call does, with the voice mode on.
- **How the samples cross.** The thread of the microphone writes 32-bit float samples into the ring of the stream, which never allocates, locks or waits there. Samples that find the ring full are lost for the voice that plays the stream, so the microphone never waits for the app, while `stream:read` always copies the newest samples that arrived.
- **When it fails.** Without a plugin of the microphone, `audio.openInput` fails with the code `unsupported`, and while the person has not granted the microphone, the plugin fails it with `denied`. A recording that stops working, such as a microphone that the person unplugs, says why in `failure`.
- **When it ends.** A recording ends with its owner and with `close`, and its stream keeps the samples that arrived before.

## Recording the mix

A tap hears the mix, the sound that the output plays, so an app records its own sound together with a capture of its screen, or hands its sound to a plugin that streams or saves it. A tap can also hear one bus alone, such as the music that a visualizer draws or the voices that a chat records. [`audio.openTap`](../lua-api/audio.md#audioopentapoptions) opens one.

- **What a tap hears.** The mix as it leaves the master bus for the output, after the effects of every bus and the mute of the output. With the option `bus` it hears that bus and the buses under it, after the volume, the mute and the effects of the bus, and before the bus above it changes the sound. A tap hears the same frames on every platform: the audio device of a desktop or a phone, the output of a browser page or of a port, and the time that a mixer keeps without an output or while an interruption holds it. While that time stands still, such as in the background, no frames arrive. The tap hears each block when the mix makes it, a little before the output plays it, so the part of the last block that the output still holds when it stops never plays.
- **How the frames cross.** The thread that mixes writes every block into a ring of the tap, which the tap allocates once when it opens. It never allocates, locks or waits there. A reader that falls behind loses the newest frames, which the tap counts in `dropped`, and the mix goes on.
- **How Lua reads them.** The app reads a tap once per frame, and one call takes every frame that arrived since the last read, as a string of float samples or into a float buffer. So the sound never reaches Lua one block at a time.
- **What it costs.** Nothing while no tap is open, besides one check for each block the mix makes. Each open tap costs one copy of the mix.
- **When it ends.** A tap ends with its owner, with `close`, when its bus is removed, when nothing holds it any longer and when the app ends. A closed tap keeps the frames that wait in it.

```lua
local audio = require('haylen.audio')
local scene = require('haylen.scene')

-- Keeps the last frames of the mix of the scene in memory, for a clip that the player shares.
scene.push({
    enter = function(self)
        self.tap = audio.openTap({owner = self})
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

A plugin reaches the same tap from C++ with `Mixer::openTap`, as [From C++](#from-c) shows, and reads it on a thread of its own, such as the thread of an encoder.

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
- A computer whose only headset is unplugged, a sound server of Linux that ends, or a phone whose new route opens no stream, while the app plays.

The app runs as usual. The log writes one warning, and `audio.outputAvailable()` returns `false`, so an app can tell the player that its sound is off. The warning says that the app could not open the audio output and runs without sound until the system allows it, and then what the person can check for the problem that the system reported: no audio device, a system that denied the output, another app that holds the output for itself, an output that does not play the sample rate or the channels of the app, a system out of memory, or another failure of the system. The audio output of a browser or a port gives its own sentence, such as the page that the browser served over plain `http`.

Without an output the mixer keeps time by itself. Every frame it mixes the time that passed and throws the samples away. So everything goes on exactly as it would out loud. Voices play to their end, loops repeat, and fades and crossfades finish. Effect tails ring out, the voice limit stops the voice with the lowest priority, and positional voices follow the listener. Time stands still for the audio while the app is in the background, as it does with an output.

An interruption that ends while the system still refuses the audio ends all the same. The voices resume, the engine publishes `audioResumed`, the log warns once and the app goes on without an output. Whenever the app becomes active and whenever an interruption ends, the engine tries again to open the output, without a new warning. So the sound comes back as soon as the system offers it. An output that went away while it played, that asks for no sound for 3 seconds of frames or that the system refuses to start, such as one whose speakers left while it rested, also tries to open again every 2 seconds, since no system tells the app that speakers came back. The log tells when it did.

The system may also take long to open the device, or never answer. For example, the iOS simulator blocks inside AudioToolbox while it opens the device, when the audio service of the Mac hangs. The system ends an app that waits for that on its main thread. So the engine opens the device on a thread of its own, when the app starts and whenever it opens the output again. It stops and closes the device on that thread too, since the system may wait for the last sound to play, as Bluetooth headphones do, and the next output opens once the one before closed. An app that stops waits for its output for 2 seconds at most. Meanwhile the frames go on without sound, as `audio.outputOpening()` tells, and the app plays sound from the first frame after the device opened. A device that does not answer within 3 seconds of frames makes the log write one warning, and the log tells when the device answers at last. Browsers have no threads, and the output of a page opens at once. Tests simulate a device that refuses to open or never answers with the output that `test::TestDevice::setAudioOutput` gives the headless platform, as the [testing guide](../tools/testing.md) describes.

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

- The class `haylen::audio::Mixer` of `haylen/audio/Mixer.hpp`, which the audio of the app owns and `engine.getService<haylen::audio::Audio>().getMixer()` returns, offers voices, buses, music, process modes, effects and positional audio. Its options are the structures `Mixer::PlayOptions` and `Mixer::MusicOptions`. C++ code names a bus by its `Mixer::BusId`, which `Mixer::addBus` returns for a new bus and `Mixer::findBus` returns for a name, and keeps it until the bus leaves with the `core::Lifetime` that `addBus` takes as its owner or with `Mixer::removeBus`, while the constants `Mixer::kMaster`, `kMusic`, `kSfx`, `kUi` and `kAmbience` name the buses that every mixer starts with. Names of buses belong to scripts and files, so the Lua API and the settings take names, and `Mixer::getBusName` gives the name of an id. The method `Mixer::play` also takes a `std::shared_ptr<platform::AudioStream>` to play an audio stream. Code that plays through whichever mixer the app chose, the built-in one or the one of a plugin, plays through `haylen::audio::MixerClient` instead, as [the mixer for plugins of any language](#the-mixer-for-plugins-of-any-language) shows.
- The class `haylen::audio::Sound` of `haylen/audio/Sound.hpp` holds decoded or streamed sound data. The methods `Sound::decode` and `Sound::stream` make it from the `audio::Decoders` of the engine and a `std::shared_ptr<io::PackageReader>` of an encoded file, such as the one `Package::openAssetReader` returns or an `io::MemoryReader` of bytes in memory, and `Sound::fromSamples` makes it from spans of float or 16-bit samples.
- The class `haylen::audio::Waveform` of `haylen/audio/Waveform.hpp` is the waveform of a whole sound. The method `Waveform::measure` reads a sound into its columns on the thread that calls it, so a task of the task pool runs it, and `Waveform::getColumns` and `Waveform::getRange` read the lowest and the highest sample of a column or of a share of the sound.
- The class `haylen::audio::EffectFactory` of `haylen/audio/EffectFactory.hpp` makes an effect by the name of its kind, such as one that a file names, with the options that an `EffectFactory::Options` reads for it.
- The effects are `audio::FilterEffect`, `audio::Delay`, `audio::Reverb`, `audio::EarlyReflections`, `audio::Limiter`, `audio::Compressor`, `audio::Distortion`, `audio::Chorus`, `audio::Flanger`, `audio::Gain`, `audio::PitchShift`, `audio::Bitcrusher` and `audio::Analyzer`, made with `std::make_shared` and their settings structures. A chain in C++ is the list of effects in `Mixer::PlayOptions::effects`, or the effects that `Mixer::addBusEffect` adds in order. The frame thread reads an analyzer with `Analyzer::readFrequencies` and `Analyzer::readWaveform` into spans of floats.
- The class `haylen::audio::Session` of `haylen/audio/Session.hpp` holds the rules that combine the requests of the audio session, and the service `haylen.audio.Session`, which `engine.getClient<haylen::audio::SessionClient>()` returns, takes the requests of C++ code and plugins with `addRequest` and an owner, while `Mixer::setBusSession` lets a bus play without holding the session and `Mixer::setYield` makes the mixer yield.
- The structure `haylen::audio::Emitter` of `haylen/audio/Emitter.hpp` is the place of a positional voice, with its `Emitter::Space`, its position, its velocity, its direction and its `Emitter::Cone`, which `PlayOptions::emitter` and `Mixer::setEmitter` take and `Emitter::onPlane` makes for a 2D scene. The structure `haylen::audio::Spatialization` of `haylen/audio/Spatialization.hpp` holds the settings of one space, which `Mixer::setSpatialization` changes and `Spatialization::getDefault` gives.
- The class `haylen::audio::Spatializer` of `haylen/audio/Spatializer.hpp` turns the listener, an emitter, its velocity and the settings of its space into the gain, pan and pitch of a voice, a `Spatializer::Mix`. The mixer runs one for every positional voice of both spaces, the `audio::PanSpatializer` by default, and a plugin replaces it with its own through `Mixer::setSpatializer`, while `Mixer::getSpatialMix` returns what it gave a voice, with the azimuth, the elevation and the distance that a binaural voice plays from.
- The class `haylen::audio::HrtfSet` of `haylen/audio/HrtfSet.hpp` holds the impulse responses of the ears of a head. The audio plugin adds the asset type `hrtfSet`, which reads a `.hrtf` file into a `std::shared_ptr<const HrtfSet>`. Its constructor takes a sample rate and an `HrtfSet::Response` for each direction, and `HrtfSet::generate` makes the set of the average head. The method `Mixer::setHrtfSet` gives it to the binaural voices, `Mixer::setPanningModel` and `Mixer::setBusPanningModel` choose a `Mixer::PanningModel`, `PlayOptions::panningModel` chooses it for a play, and `Mixer::setHeadphones` takes the `Mixer::Headphones` that the platform reports, which the model `Auto` follows. The field `Setup::maxBinauralVoices` bounds the binaural voices of a mixer.
- The class `haylen::audio::Capture` of `haylen/audio/Capture.hpp` is a recording of the audio input that a plugin of the microphone provides as `haylen.audio.Input`. The method `Capture::open` takes the engine, a `Capture::Options` and the `core::Lifetime` of its owner, throws a `core::ContractError` with the code `unsupported` or the error of the input, such as `denied`, and the samples arrive in the `std::shared_ptr<platform::AudioStream>` of `Capture::getStream`, which `Mixer::play` plays.
- The class `haylen::audio::Tap` of `haylen/audio/Tap.hpp` is a tap on the mix or on one bus, which `Mixer::openTap` opens with room for a number of frames. One thread at a time reads it with `Tap::read` into a span of floats, the frame thread or a thread of a plugin, and `Tap::close` ends it on the frame thread.

The engine applies its pause through `Mixer::setProcessPaused`. The method `Mixer::deviceEventReceived` delivers device events on the frame thread, and the audio plugin turns them into the interruptions and events above. The method `Mixer::isOutputAvailable` tells whether the mix reaches an audio device. A mixer made without a device mixes on demand through `render`, which tests and offline tools use. Every mixer takes the `core::JobSystem` whose I/O pool decodes its streamed voices.

```cpp
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/core/Engine.hpp"

void muffleMusic(haylen::core::Engine& engine) {
    auto muffle = std::make_shared<haylen::audio::FilterEffect>(haylen::audio::FilterEffect::Kind::Lowpass, haylen::audio::FilterEffect::Settings{.cutoff = 600.0F});
    haylen::audio::Mixer& mixer = engine.getService<haylen::audio::Audio>().getMixer();
    mixer.addBusEffect(haylen::audio::Mixer::kMusic, muffle);
    const haylen::audio::Mixer::BusId footsteps = mixer.addBus("footsteps", {.parent = haylen::audio::Mixer::kSfx});
    mixer.setBusVolume(footsteps, 0.5F);
    mixer.setSpatialization(haylen::audio::Emitter::Space::Plane, {.model = haylen::audio::Spatialization::Model::Inverse, .minDistance = 50.0F});
}
```

The class `haylen::audio::Audio` of `haylen/audio/Audio.hpp` is the audio of the app, the service `haylen.audio.Audio` that gives the mixer with `getMixer` and turns the sound in the background off and on with `setBackground`. The built-in `audio::AudioPlugin` provides it. A plugin replaces the whole audio of the app when it provides the service with a mixer of its own and the app chooses it, such as a plugin that mixes through another audio library. Then the sounds, the videos, the sounds of the themes, the Lua API and the statistics all play through the chosen mixer. The plugin opens its mixer with `openMixer` as it starts and ends it with `endMixer` as it stops. From then on `getMixer` answers a mixer without an output and without voices, so a part of the engine that stops later, such as a model that still sounds, finds nothing left to stop.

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
        openMixer({.sampleRate = 44100}, engine.getJobs());
    }

    void stop(haylen::core::Engine& engine) override {
        endMixer(engine.getJobs());
    }

    void setBackground(haylen::core::Engine& engine, bool value) override {
        engine.setBackgroundAudio(value);
    }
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
    return mixer.openTap(mixer.getSampleRate() / 2);
}

// Moves the frames that arrived into the buffer of the encoder and returns how many it moved.
std::size_t readForEncoder(haylen::audio::Tap& tap, std::vector<float>& samples) {
    samples.resize(tap.getAvailableFrames() * tap.getChannels());
    return tap.read(samples);
}
```
