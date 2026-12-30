# 📖 `haylen.audio`

The module `haylen.audio` plays sounds and music. Use it to play voices and music, group sounds into buses with effects, place sounds in the world, record the mix and read the state of the audio output. The [audio guide](../audio/audio.md) explains voices, buses, process modes, positional audio and the sessions of each platform.

```lua
local audio = require('haylen.audio')
```

## Functions

### Sounds and voices

A sound is the audio data of a file. Load it with [`haylen.assets`](assets.md) from a WAV, Ogg Vorbis, Ogg Opus, MP3 or FLAC file, or make it from bytes with [`audio.newSound`](#audionewsoundbytes-options). A sound loads decoded into memory by default, which suits short effects. The asset option `stream = true` keeps the file encoded and decodes it while it plays, which suits music of any length, as the [audio guide](../audio/audio.md#streamed-sounds) explains.

A voice is one playback of a sound. Every call to `audio.play` starts a new voice and returns its [`Voice`](#voice), the handle that controls it. The same sound may play on many voices at once.

- The handle of a voice that already ended stays valid, and its calls do nothing. So an app never has to check a voice before it stops it.
- At most 128 voices play at once. A new voice beyond that stops another voice that is not music: the one with the lowest `priority`, then the quietest of those, then the oldest.
- Every stop, pause and steal fades over at least 5 milliseconds, so a sound cut in the middle never clicks.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local jump = assets.load('sfx/jump.wav')
local theme = assets.load('music/theme.ogg', 'sound', {stream = true})

local voice = audio.play(jump)
audio.playMusic(theme)
print(voice.active)
```

#### audio.newSound(bytes, options)

Makes a [`Sound`](#sound) from bytes in memory, such as a recording that a plugin returns or audio the app downloaded or made itself. The value `bytes`, a string or a [data view](bridge.md#data-views), holds either a whole WAV, Ogg Vorbis, Ogg Opus, MP3 or FLAC file, or raw samples when `options.format` is given. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stream` | boolean | `false` | Keeps a file encoded and decodes it while it plays, a small window at a time, like the `stream` option of assets. The string itself stays in memory. |
| `format` | string | none | Marks the bytes as raw samples: `'float32'` for 32-bit floats from -1 to 1, or `'int16'` for 16-bit integers, which become floats. |
| `sampleRate` | integer | none | The sample rate of raw samples in hertz. Raw samples need it. |
| `channels` | integer | none | The channels of raw samples. Raw samples need it. |

Raw samples are interleaved by channel, one sample for every channel in each frame. They use the byte order of the device, which is little-endian on every platform the engine runs on.

These errors can happen:

- Bytes that are not a sound file raise `Audio data is not a file of a sound format that the engine or a plugin decodes, which are <extensions>.`, with the extensions of the formats that the [decoders](../audio/audio.md#sound-formats-of-plugins) read.
- A file or raw samples without a single sample raise `Audio data contains no samples.`.
- A file or raw samples with a sample that is not a finite number raise `The sound holds a sample that is not a finite number, which would silence the bus that plays it. Make the sound again without such samples.`. With `stream = true`, the voice ends where it reaches the sample, and the engine reports the error.
- A file that decodes whole and declares more than 254 channels raises `The sound declares <count> channels, while a sound takes from 1 to 254. Convert the sound to fewer channels, such as 2.`.
- A file that decodes to more than 134217728 samples raises `The audio decodes to more than 134217728 samples, so it plays only as a stream.`, and plays with `stream = true`.
- A file with `stream = true` whose header declares a sample rate above 384000 or more than 254 channels raises `The sound declares a sample rate of <rate> with <count> channels, while a streamed sound takes a sample rate from 1 to 384000 and from 1 to 254 channels. Convert the sound to a format in that range, such as 48000 with 2 channels.`, since each voice keeps a second of its frames ahead.
- A `format` other than the two names raises `The option "format" of "newSound" is invalid: unknown value '<format>'.`.
- Raw samples without `sampleRate` or `channels` raise `Raw audio needs a sample rate and channels.`.
- Bytes that do not fill whole samples raise `Samples of this format take <n> bytes each, which <m> bytes do not fill.`.
- Samples that do not fill whole frames raise `Raw audio samples come in whole frames, one sample for every channel.`.
- A `sampleRate` or `channels` given for a file raises `Only raw samples take a sample rate and channels, together with their format.`.
- Raw samples with `stream = true` raise `Raw samples are decoded already, so they cannot stream.`.

```lua
local async = require('async')
local audio = require('haylen.audio')
local bridge = require('haylen.bridge')

-- A quarter second of a 440 Hz tone, made in Lua as 16-bit samples at 22050 Hz.
local samples = {}
for index = 1, 5512 do
    samples[index] = string.pack('<h', math.floor(math.sin(index * 2 * math.pi * 440 / 22050) * 8000))
end
local beep = audio.newSound(table.concat(samples), {format = 'int16', sampleRate = 22050, channels = 1})
audio.play(beep)

async.spawn(function()
    -- The native part of a plugin answers with a recording as the bytes of a WAV file.
    local recording = bridge.callAsync('recorder.lastRecording'):await()
    if recording then
        audio.play(audio.newSound(recording.wav))
    end
end)
```

#### audio.newStream(options)

Makes an [`AudioStream`](#audiostream) that the app fills with samples while it plays, such as a synthesizer, a tracker or audio that the app decodes itself. The app pushes the samples of a frame in one call of [`stream:push`](#streampushsamples-frames), never one call for each sample, and the stream plays as a voice with a bus, effects and a position. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | integer | `48000` | The samples of each channel in one second, from `8000` to `192000`. The voice resamples them to the rate of the mixer. |
| `channels` | integer | `1` | The channels of each frame, from `1` to `8`. |
| `capacity` | integer | A fifth of a second | The frames that the ring of the stream holds. A larger ring survives a slow frame, and a smaller one plays what the app pushes sooner. |

A rate, a channel count or a capacity outside its range raises an error that names the range, and any other key raises `Unknown option "<key>".`.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')
local scene = require('haylen.scene')

local stream = audio.newStream({sampleRate = 48000, channels = 1, capacity = 4800})
local block = collections.newFloatBuffer(4800)
local phase = 0

scene.push({
    enter = function(self)
        self.voice = stream:play({bus = 'sfx', volume = 0.5})
    end,
    update = function(self, dt)
        -- Fills the room that the voice made since the last frame with a sine wave of 440 hertz.
        local frames = stream.capacity - stream.buffered
        for index = 1, frames do
            block[index] = math.sin(phase) * 0.3
            phase = phase + 2 * math.pi * 440 / stream.sampleRate
        end
        stream:push(block, frames)
    end,
    exit = function(self)
        self.voice:stop()
    end,
})
```

#### audio.openSoundAsync(address, options)

Returns a promise of a streamed [`Sound`](#sound) that plays a file of a server, such as a podcast or a radio station, from its `http` or `https` address. The file arrives in blocks through a cache in the storage of the app, and each voice plays a block only once it arrived, as [remote sounds](../audio/audio.md#remote-sounds) describes. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `cacheSize` | integer | `33554432` | The bytes that the cache of the file holds at most, which must hold twice the read-ahead and a block of 64 KiB more. |
| `readAhead` | number | `10` | The seconds of sound past the time of each voice that travel ahead of it, from the bitrate of the file. A live source reads as fast as it sends. |
| `timeout` | number | `30` | The seconds that the opening waits for the answer of the server, and that a range waits for bytes before it is asked for again, above `0` and up to a day. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The sound of a server that answers ranges seeks anywhere, and the sound of a server that sends the whole file seeks inside its cache. A live source, whose answer tells no length, gives a sound whose `seekable` is `false`, whose voices play forward only. The promise rejects with the code `timeout` for a server that does not answer or sends no bytes within `timeout`, with `offline`, `interrupted`, `tls` or another code of a request that failed for a server that the app could not reach, with `failed` and the message of the server for an answer that it refuses, such as a status of `404`, with the code `unsupported` in an app without the plugin `haylen.net.remote-files`, and with a message that says what to raise when the read-ahead takes more than half of the cache.

```lua
local async = require('async')
local audio = require('haylen.audio')

async.spawn(function()
    local station, message = audio.openSoundAsync('https://example.com/radio/live.ogg'):await()
    if not station then
        print(message)
        return
    end
    audio.playMusic(station)
    print(station.seekable) -- false
end)
```

#### audio.play(sound, options)

Starts a voice for `sound` and returns its [`Voice`](#voice). The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bus` | string | `'sfx'` | The [bus](#buses) the voice plays through. |
| `volume` | number | `1` | The volume of the voice, where `1` is the level of the file. |
| `pitch` | number | `1` | The speed and pitch, above `0`. The value `2` plays one octave higher and twice as fast. |
| `pitchVariation` | number | `0` | Picks the pitch of this play at random between `pitch - pitchVariation` and `pitch + pitchVariation`, so a sound that repeats never sounds exactly the same. It is at least `0` and smaller than `pitch`. |
| `pan` | number | `0` | The stereo position, from `-1` on the left to `1` on the right. On a [surround layout](#audiochannellayout) the voice turns toward the front speaker of its side, which a pan of `1` reaches. |
| `lowFrequencySend` | number | `0` | The share of the voice, from `0` to `1`, that the low-frequency channel of a layout with one plays, such as the rumble of an explosion. |
| `loop` | boolean | `false` | Repeats the sound until the voice stops. |
| `fadeIn` | number | `0` | Seconds to fade in from silence. |
| `startAt` | number | `0` | Seconds into the sound where the voice starts. A voice that starts past the end of its sound plays nothing. |
| `loopStart`, `loopEnd` | number | `0` and the length | The part of a looping voice that repeats, in seconds. The voice plays from its start to `loopEnd` once, then repeats from `loopStart` without a gap, also for streamed sounds. |
| `x`, `y` | number | none | A position on the plane of a 2D scene, in the units of its world, which makes the voice [positional](#positional-audio). When only one is given, the other is `0`. |
| `position` | `Vec3` or `Vec2` | none | A position that makes the voice positional instead of `x` and `y`: a `Vec3` in the world of a 3D scene, in meters, or a `Vec2` on the plane of a 2D scene. |
| `velocity` | `Vec3` | measured | How fast the voice moves, in units of its space per second, which the Doppler effect reads. Without it, the engine measures the velocity from the movement of the voice between frames. |
| `direction` | `Vec3` | `(0, 0, -1)` | The direction that the cone of the voice faces. |
| `cone` | table | every direction | The [cone](#cones) of a voice that sounds louder in front of it, such as a speaker: `innerAngle`, `outerAngle` and `outerGain`. |
| `falloff` | table | the settings of the space | The [falloff](#falloffs) of a voice that fades in its own way with its distance, such as a small bell beside a loud engine. |
| `processMode` | string | `'inherit'` | When the voice plays during the game pause: `'inherit'`, `'pausable'`, `'whenPaused'`, `'always'` or `'disabled'`. The mode `'inherit'` takes the mode of the bus. |
| `effects` | list | none | [Effects](#effects) from `audio.newEffect` that process the voice in order, before its bus. |
| `priority` | integer | `128` | From `0` to `255`. When every voice is busy, a new voice stops the voice with the lowest priority first, so dialogue and interface sounds outlast sounds that matter less. |
| `panningModel` | string | `'inherit'` | How a positional voice sounds from its place: `'speakers'`, `'hrtf'`, `'auto'` or `'inherit'`, which takes the model of the bus. See [binaural sound](#binaural-sound). |

A call that raises an error stops no voice, even when every voice is busy. These errors can happen:

- An unknown key raises `Unknown option "<key>".`.
- An unknown bus raises `The audio bus "<name>" does not exist. Add it with "audio.addBus" first.`.
- A `volume`, `pan`, `startAt`, `x`, `y`, `position` or `velocity` that is not a finite number, such as `0 / 0` or `math.huge`, raises `Audio needs a finite volume.`, `Audio needs a finite pan.`, `Audio needs a finite start time.`, `Audio needs a finite position.` or `Audio needs a finite velocity.`.
- Both `x` or `y` and `position` raise `A voice takes "x" and "y" on the plane of a 2D scene or "position", not both.`.
- A `velocity`, `direction`, `cone` or `falloff` without a place raises `The options "velocity", "direction", "cone" and "falloff" need the place of the voice in "x" and "y" or in "position".`.
- A bad `direction`, `cone` or `falloff` raises the errors of the [`emitter`](#voiceemitter) of a voice.
- A `pitch` that is not a finite number above `0` raises `Audio needs a finite pitch above 0.`.
- A bad `pitchVariation` raises `A pitch variation must be at least 0 and smaller than the pitch.`.
- A `fadeIn` below `0`, longer than a day or not a number raises `Audio needs a fade from 0 to 86400 seconds.`.
- Loop points outside the sound or in the wrong order raise `A loop needs 0 <= loopStart < loopEnd <= the length of the sound.`.
- Loop points closer than one frame of the sound raise `A loop needs to span at least one frame of the sound.`.
- A `priority` outside `0` to `255` raises `The priority of a voice runs from 0 to 255.`.
- An `effects` value that is not a list of effects raises `The option "effects" must be a list of audio effects and descriptions of them.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local step = assets.load('sfx/step.wav')
local fire = assets.load('sfx/fire.ogg')
local click = assets.load('ui/click.wav')

audio.play(step, {volume = 0.6, pitchVariation = 0.1})
audio.play(fire, {bus = 'ambience', loop = true, fadeIn = 2, x = 400, y = 120})
audio.play(click, {bus = 'ui', pan = -0.3, startAt = 0.02, priority = 200})
audio.play(click, {bus = 'ui', processMode = 'always', effects = {audio.newEffect('highpass', {cutoff = 400})}})
audio.play(fire, {loop = true, position = {2, 0, -5}, cone = {innerAngle = math.pi / 2, outerAngle = math.pi, outerGain = 0.3}})
```

#### audio.stopAll(options)

Stops every voice, music included. The option `fadeOut` fades them out over that many seconds, `0` by default.

```lua
local audio = require('haylen.audio')

audio.stopAll({fadeOut = 0.3})
```

#### audio.pauseAll()

Pauses every voice that exists now, music included, such as while a cutscene or a dialog takes over. Voices that start afterwards play as usual.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.play(assets.load('sfx/rain.ogg'), {bus = 'ambience', loop = true})
audio.pauseAll()
audio.play(assets.load('ui/open.wav'), {bus = 'ui'})
```

#### audio.resumeAll()

Resumes the voices that `audio.pauseAll` paused. A voice stays paused when the app paused it with `voice:pause()`, or when the game pause or an interruption holds it.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true})
local rain = audio.play(assets.load('sfx/rain.ogg'), {bus = 'ambience', loop = true})
radio:pause()
audio.pauseAll()
audio.resumeAll()
print(radio.paused, rain.paused) -- true false
```

#### audio.voiceCount()

Returns how many voices exist. The engine releases the voices that ended once per frame, so a voice that just ended counts until the end of the frame.

```lua
local audio = require('haylen.audio')

print(audio.voiceCount())
```

#### audio.seedVariation(seed)

Seeds the random generator behind `pitchVariation` with an integer from `0`. The same seed picks the same pitches again, which replays and tests need. A negative seed raises a bad argument error with `expected a non-negative integer`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local step = assets.load('sfx/step.wav')
audio.seedVariation(42)
for _ = 1, 3 do
    print(audio.play(step, {pitchVariation = 0.1}).pitch)
end
```

#### audio.setLimit(sound, limit)

Bounds how one sound plays, so a sound that many objects trigger in one frame never stacks into a blast. The table `limit` holds these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `voices` | integer | `0` | How many voices of the sound play at once. The value `0` sets no bound. |
| `cooldown` | number | `0` | The seconds of app time between two plays of the sound. |
| `steal` | string | `'oldest'` | What a play beyond `voices` does: `'oldest'` stops the oldest voice of the sound, `'quietest'` stops the quietest one, and `'none'` starts nothing. |

A play that the limit refuses returns a voice that already ended, so the calls that follow it do nothing. A limit without `voices` and without `cooldown` removes the limit. A limit lasts as long as the sound exists.

An unknown key raises `Unknown option "<key>".`. A bad `steal` raises `The "steal" of a sound limit must be "oldest", "quietest" or "none".`. A negative or infinite cooldown raises `The cooldown of a sound must be a finite number of seconds from 0.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

-- Fifty coins collected in one frame play as four voices at most.
local coin = assets.load('sfx/coin.wav')
audio.setLimit(coin, {voices = 4, cooldown = 0.03, steal = 'oldest'})
for _ = 1, 50 do
    audio.play(coin, {pitchVariation = 0.05})
end
```

#### audio.limit(sound)

Returns the limit of a sound as a table `{voices, cooldown, steal}`, or `nil` when it has none.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local coin = assets.load('sfx/coin.wav')
audio.setLimit(coin, {voices = 4})
print(audio.limit(coin).voices, audio.limit(coin).steal) -- 4 oldest
```

#### audio.setHoldingPlays(value)

Holds the plays of sounds while `value` is `true`: `audio.play` and `audio.playMusic` start nothing and return a voice that already finished, as a play within the cooldown of its sound does, while the voices that already play go on. The engine holds them by itself while [`snapshots.setResimulating`](snapshots.md#snapshotssetresimulatingvalue) marks the steps that play again, so a sound of a step never plays twice, and an app calls it only to hold the plays for a reason of its own.

```lua
local audio = require('haylen.audio')

audio.setHoldingPlays(true)
print(audio.play(jump).active) -- false
audio.setHoldingPlays(false)
```

#### audio.holdingPlays()

Returns whether the plays of sounds are held.

```lua
print(audio.holdingPlays())
```

### Music

Music plays one track at a time, on a voice of its own. When every voice is busy, the other voices stop before the music voice. The [audio guide](../audio/audio.md#music) explains crossfades and intro loops.

#### audio.playMusic(sound, options)

Starts a music track, crossfades from the track before and returns the [`Voice`](#voice) of the new track, which controls the track like any voice: `music:pause()` and `music:play()` pause the music alone, its `time` moves through the track, and its `volume`, `music:addEffect` and `music:stop` reach the track. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bus` | string | `'music'` | The bus the track plays through. |
| `volume` | number | `1` | The volume of the track. |
| `fade` | number | `1` | The seconds of the crossfade. The old track fades out while the new one fades in. |
| `loop` | boolean | `true` | Repeats the track. |
| `startAt` | number | `0` | Seconds into the track where it starts, such as where the player left a song. |
| `loopStart`, `loopEnd` | number | `0` and the length | The part of a looping track that repeats, so one file plays its intro once and repeats the rest without a gap. |

- When the track already plays or is paused, it keeps its voice, which the call returns. Only its volume changes.
- A paused track that the next track replaces stops without sounding again, and the next track plays.
- A track that cannot play, such as one for an unknown bus, raises the errors of [`audio.play`](#audioplaysound-options) and leaves the current track playing.
- A track that the [limit](#audiosetlimitsound-limit) of its sound refuses returns a voice that already ended and leaves the current track playing.
- An unknown key raises `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local calm = assets.load('music/calm.ogg', 'sound', {stream = true})
local battle = assets.load('music/battle.ogg', 'sound', {stream = true})

audio.playMusic(calm, {volume = 0.8})
local music = audio.playMusic(battle, {fade = 2, loopStart = 8, loopEnd = 72})

-- The pause menu holds the music alone, while the interface sounds keep playing.
music:pause()
music:play()
```

#### audio.stopMusic(options)

Stops the music track. The option `fadeOut` fades the track out over that many seconds, `1` by default, and `0` stops it at once.

```lua
local audio = require('haylen.audio')

audio.stopMusic()
audio.stopMusic({fadeOut = 0})
```

#### audio.music()

Returns the sound of the music track that plays or is paused, or `nil` when no music plays. A track whose voice `voice:stop` stopped counts as over, even while it fades out.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local theme = assets.load('music/theme.ogg', 'sound', {stream = true})
if audio.music() ~= theme then
    audio.playMusic(theme)
end
```

### Buses

A bus is a group of voices with one volume, one mute, one process mode and one chain of effects. Buses form a tree under `master`, which starts with the buses `music`, `sfx`, `ui` and `ambience`. The volume of a voice is multiplied by the volume of its bus and of every bus above it. The [audio guide](../audio/audio.md#buses) explains the tree and its pause modes. The functions `preferences.capture()` and `preferences.apply()` of [`haylen.preferences`](preferences.md) save and restore the volume and mute of every bus.

#### audio.addBus(name, options)

Adds a bus. A name that is empty or that another bus uses raises `An audio bus needs a non-empty name that no other bus uses, not "<name>".`. An unknown parent raises `The audio bus "<parent>" does not exist. Add it with "audio.addBus" first.`.

The optional `options` table holds:

| Option | Default | Description |
| --- | --- | --- |
| `parent` | `'master'` | The bus that the new bus plays through. |
| `owner` | | The scene or object whose end removes the bus, the way [`audio.removeBus`](#audioremovebusname) does. A bus without an owner lives as long as the app. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.addBus('voices')

local Forest = {}

-- The bus of the footsteps lives as long as the scene.
function Forest:enter()
    audio.addBus('footsteps', {parent = 'sfx', owner = self})
    audio.play(assets.load('sfx/step.wav'), {bus = 'footsteps'})
end
```

In development, a bus that a module adds while it loads belongs to the module. When hot reload runs the module again, the new bus of the same name keeps the volume and the mute and takes what played on the one before.

#### audio.removeBus(name)

Removes a bus with its effects. The voices that play on it and the buses under it go on in its parent, and the sends and the zones that used it lose it. So stop first the sounds that should not go on. The buses that every mixer starts with stay, and removing one raises `Every mixer keeps the audio bus "<name>". Remove only a bus that the app added.`.

```lua
local audio = require('haylen.audio')

audio.addBus('radio', {parent = 'sfx'})
audio.removeBus('radio')
```

#### audio.setBusVolume(bus, volume, options)

Changes the volume of a bus. The option `fade` fades to it over that many seconds, `0` by default. A negative volume becomes `0`. A volume that is not finite raises `Audio needs a finite bus volume.`.

```lua
local audio = require('haylen.audio')

audio.setBusVolume('music', 0.5)
audio.setBusVolume('master', 0, {fade = 1.5})
```

#### audio.busVolume(bus)

Returns the volume last set on a bus. During a fade it returns the volume the fade goes to.

```lua
local audio = require('haylen.audio')

print(math.floor(audio.busVolume('sfx') * 100) .. ' percent')
```

#### audio.setBusMuted(bus, muted)

Mutes or unmutes a bus without changing its volume. So unmuting brings back the level the player chose.

```lua
local audio = require('haylen.audio')

audio.setBusMuted('music', true)
```

#### audio.busMuted(bus)

Returns `true` while a bus is muted.

```lua
local audio = require('haylen.audio')

audio.setBusMuted('sfx', not audio.busMuted('sfx'))
```

#### audio.setBusProcessMode(bus, mode)

Sets the process mode that the voices of a bus inherit: `'inherit'`, `'pausable'`, `'whenPaused'`, `'always'` or `'disabled'`. Child buses in `'inherit'` follow it too.

```lua
local audio = require('haylen.audio')
local haylen = require('haylen')

-- The music now stops with the game.
audio.setBusProcessMode('music', 'pausable')
haylen.setPaused(true)
```

#### audio.busProcessMode(bus)

Returns the process mode of a bus as it was set, `'inherit'` included.

```lua
local audio = require('haylen.audio')

print(audio.busProcessMode('music'), audio.busProcessMode('sfx'), audio.busProcessMode('master')) -- always pausable inherit
```

#### audio.setBusPanningModel(bus, model)

Sets the panning model that the positional voices of a bus inherit: `'inherit'`, `'auto'`, `'speakers'` or `'hrtf'`. Every bus starts with `'inherit'`, child buses in `'inherit'` follow their parent, and `master` resolves `'inherit'` to `'auto'`. The section [binaural sound](#binaural-sound) explains each model.

```lua
local audio = require('haylen.audio')

-- The footsteps of the game always play around the head, with or without headphones.
audio.addBus('steps', {parent = 'sfx'})
audio.setBusPanningModel('steps', 'hrtf')
```

#### audio.busPanningModel(bus)

Returns the panning model of a bus as it was set, `'inherit'` included.

```lua
local audio = require('haylen.audio')

print(audio.busPanningModel('master')) -- inherit
```

#### audio.buses()

Returns the names of every bus in the order they were created, starting with `master`, `music`, `sfx`, `ui` and `ambience`.

```lua
local audio = require('haylen.audio')

for _, bus in ipairs(audio.buses()) do
    print(bus, audio.busVolume(bus), audio.busMuted(bus))
end
```

#### audio.busStats()

Returns one table per bus, in the order of `audio.buses()`, for debug overlays and tests. Each table counts the voices that play through the bus itself.

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the bus. |
| `voices` | integer | The voices on the bus. |
| `playing` | integer | The voices that play now. |
| `paused` | integer | The voices that the app, `audio.pauseAll`, an interruption or the game pause holds. |
| `processing` | boolean | Whether the process mode of the bus runs in the current pause state. |

```lua
local audio = require('haylen.audio')

for _, bus in ipairs(audio.busStats()) do
    print(bus.name, bus.voices, bus.playing, bus.paused, bus.processing)
end
```

#### audio.emitters()

Returns the emitter of every positional voice, the paused voices among them, as a list of the tables that [`voice.emitter`](#voiceemitter) returns, for debug overlays and maps of the sounds. The debug drawing [`audio`](debug.md#drawings) shows them in the world.

```lua
local audio = require('haylen.audio')

for _, emitter in ipairs(audio.emitters()) do
    print(emitter.space, emitter.position)
end
```

### Effects

An effect changes the sound of a bus or of a voice, such as a filter, an echo or a room. The function `audio.newEffect` makes one of these types: [`FilterEffect`](#filtereffect), [`Delay`](#delay), [`Reverb`](#reverb), [`EarlyReflections`](#earlyreflections), [`Limiter`](#limiter), [`Compressor`](#compressor), [`Distortion`](#distortion), [`Chorus`](#chorus), [`Flanger`](#flanger), [`Gain`](#gain), [`PitchShift`](#pitchshift), [`Bitcrusher`](#bitcrusher) and [`Analyzer`](#analyzer), which measures the sound and lets it through as it is. Their parameters are properties that change at any time and that tweens animate. A chain of effects can also come from a table of descriptions, which [`audio.newEffects`](#audioneweffectslist) makes into effects and which a bus and a voice also take as they are.

- Effects of one bus or one voice run in the order they were added.
- An effect processes one bus or one voice at a time.
- A voice lets the echoes and the reverb of its effects ring out after it ends. Then the effects are free again.
- An effect that moves to another bus or voice starts there without the echoes or reverb it held before.

#### audio.newEffect(kind, options)

Makes an effect of `kind`. The table `options` is optional, and it sets the properties of the new effect.

| Kind | Type | Options |
| --- | --- | --- |
| `'lowpass'`, `'highpass'`, `'bandpass'`, `'notch'`, `'allpass'` | [`FilterEffect`](#filtereffect) | `cutoff` and `q`. |
| `'peak'`, `'lowShelf'`, `'highShelf'` | [`FilterEffect`](#filtereffect) | `cutoff`, `q` and `gain`. |
| `'delay'` | [`Delay`](#delay) | `time`, `maxTime`, `feedback`, `wet` and `dry`. |
| `'reverb'` | [`Reverb`](#reverb) | `size`, `damping`, `width`, `wet` and `dry`. |
| `'earlyReflections'` | [`EarlyReflections`](#earlyreflections) | `roomSize`, `damping`, `wet` and `dry`. |
| `'limiter'` | [`Limiter`](#limiter) | `threshold` and `release`. |
| `'analyzer'` | [`Analyzer`](#analyzer) | `size`, `smoothing`, `minDecibels` and `maxDecibels`. |
| `'compressor'` | [`Compressor`](#compressor) | `threshold`, `ratio`, `knee`, `attack`, `release` and `makeup`. |
| `'distortion'` | [`Distortion`](#distortion) | `shape`, `drive`, `wet` and `dry`. |
| `'chorus'` | [`Chorus`](#chorus) | `rate`, `depth`, `delay`, `wet` and `dry`. |
| `'flanger'` | [`Flanger`](#flanger) | `rate`, `depth`, `delay`, `feedback`, `wet` and `dry`. |
| `'gain'` | [`Gain`](#gain) | `volume` and `pan`. |
| `'pitchShift'` | [`PitchShift`](#pitchshift) | `semitones`, `window`, `wet` and `dry`. |
| `'bitcrusher'` | [`Bitcrusher`](#bitcrusher) | `bits`, `downsample`, `wet` and `dry`. |

An unknown kind raises `The audio effect must be "lowpass", "highpass", "bandpass", "notch", "allpass", "peak", "lowShelf", "highShelf", "delay", "reverb", "earlyReflections", "limiter", "analyzer", "compressor", "distortion", "chorus", "flanger", "gain", "pitchShift" or "bitcrusher", not "<kind>".`. An option that the kind does not take raises `Unknown option "<key>".`, so `gain` on a `'lowpass'` raises it too. A value out of range raises the error of the property it sets.

```lua
local audio = require('haylen.audio')

local muffle = audio.newEffect('lowpass', {cutoff = 800})
local bass = audio.newEffect('lowShelf', {cutoff = 200, gain = 6})
local canyon = audio.newEffect('delay', {time = 0.4, maxTime = 2, feedback = 0.5, wet = 0.5})
local hall = audio.newEffect('reverb', {size = 0.8, damping = 0.2, wet = 0.3})
print(muffle.kind, bass.gain, canyon.time, hall.size)
```

#### audio.newEffects(list)

Makes the effects of a chain from a list and returns them in a new list, in the same order. Each entry of `list` is an effect, which the new list keeps as it is, or a description table: `kind` names the kind of [`audio.newEffect`](#audioneweffectkind-options), the other keys are its options, and an optional `name` also puts the effect under that name in the new list, so a tween or a slider reaches it by name. The new list is itself a chain that [`audio.addBusEffect`](#audioaddbuseffectbus-effect) and the `effects` option of [`audio.play`](#audioplaysound-options) take, which also take a list of descriptions directly.

- A description without a string `kind` raises `Entry <n> of the chain describes an effect without the string "kind" that names it.`.
- A `name` that is not a string raises `The name of entry <n> of the chain must be a string.`.
- An entry that is neither an effect nor a table raises `The effects of a chain are a list of audio effects and descriptions of them.`.
- An option that the kind does not take raises `Unknown option "<key>".`, and a value out of range raises the error of the property it sets.

```lua
local audio = require('haylen.audio')
local tween = require('haylen.tween')

-- A radio voice: a narrow band, squeezed and roughened, then a little quieter.
local radio = audio.newEffects({
    {kind = 'highpass', cutoff = 400},
    {kind = 'lowpass', cutoff = 3200},
    {kind = 'compressor', name = 'squeeze', threshold = -24, ratio = 6},
    {kind = 'distortion', drive = 8, wet = 0.3, dry = 0.7},
    {kind = 'gain', name = 'level', volume = 0.8},
})
audio.addBusEffect('voices', radio)
tween.to(radio.level, 2, {volume = 0.2})
print(#radio, radio.squeeze.reduction)
```

#### audio.addBusEffect(bus, effect)

Adds `effect` at the end of the chain of a bus. It processes everything the bus mixes, before the parent bus. The value `effect` may also be a list of effects and descriptions, such as the chain that [`audio.newEffects`](#audioneweffectslist) returns, whose effects join the bus in order. It raises the same errors as [`voice:addEffect`](#voiceaddeffecteffect), and a value that is neither an effect nor such a list raises `A bus takes an audio effect or a list of audio effects and descriptions of them.`.

```lua
local audio = require('haylen.audio')

audio.addBusEffect('sfx', audio.newEffect('reverb', {size = 0.85, wet = 0.4}))
audio.addBusEffect('master', audio.newEffect('highShelf', {cutoff = 6000, gain = -3}))
```

#### audio.removeBusEffect(bus, effect)

Removes `effect` from the chain of a bus. An effect that is not on the bus does nothing.

```lua
local audio = require('haylen.audio')

local underwater = audio.newEffect('lowpass', {cutoff = 500})
audio.addBusEffect('sfx', underwater)
audio.removeBusEffect('sfx', underwater)
```

#### audio.busEffects(bus)

Returns the effects of a bus in order.

```lua
local audio = require('haylen.audio')

audio.addBusEffect('music', audio.newEffect('lowpass', {cutoff = 2000}))
for _, effect in ipairs(audio.busEffects('music')) do
    print(effect.tail, effect.attached)
end
```

### Positional audio

A positional voice has a place in the world. It fades with its distance to the listener, pans by its side of the listener and can shift its pitch while it moves. A voice lives in one of two spaces, named by the strings `'plane'` and `'world'`. The plane is the plane of a 2D scene, measured in the units of its world, where `x` and `y` place a voice. The world is the world of a 3D scene, measured in meters, where a `Vec3` places a voice. The type of a place tells its space everywhere: a `Vec2`, or a table of two numbers, lies on the plane, and a `Vec3`, or a table of three, in the world, so a call names the `space` only where it takes no place. Each space has its own [settings](#audiosetspatializationsettings). The engine updates every positional voice once per frame, after the scenes update. The [spatial audio guide](../audio/spatial.md#positional-audio) explains the spaces, the fade models, cones and the Doppler effect.

#### audio.setListener(listener)

Places the listener, the point that hears, from the table `listener`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | Where the listener stands, in the units of the world, which are meters in 3D. A 2D scene keeps `z` at `0`. |
| `forward` | `Vec3` | `(0, 0, -1)` | The direction the listener faces. |
| `up` | `Vec3` | `(0, 1, 0)` | The up axis of the listener, which with `forward` gives its right, along which voices pan. |
| `velocity` | `Vec3` | `(0, 0, 0)` | How fast the listener moves, in units of the world per second, which the Doppler effect reads. |

The voices hear from the new place at once. The keys that the table leaves out take their defaults, so `audio.setListener({})` puts the listener back where it starts. The method [`camera:audioListener()`](graphics2d.md#cameraaudiolistener) of a 2D camera gives the listener that hears what its view shows, and the method [`camera:audioListener()`](graphics3d.md#cameraaudiolistener) of a 3D camera gives the listener at the camera that faces where it looks. An unknown key raises `Unknown option "<key>".`, and a listener that cannot hear raises `The listener of audio needs a finite position and velocity, and a forward and an up that are finite, not zero and not along each other.`

```lua
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        self.camera.position = {400, 300}
        audio.setListener(self.camera:audioListener())
    end,
})

audio.setListener({position = m.vec3(0, 1.7, 0), forward = m.vec3(1, 0, 0), velocity = m.vec3(2, 0, 0)})
```

#### audio.shiftOrigin(offset)

Moves the listener and every voice and [zone](#audiozone) of the space `'world'` to an origin moved by the `DVec3`, so each position is smaller by it and nothing sounds different. A 3D node tree whose [`listener3d`](#the-listener3d-component) component places the listener does it by itself as its origin moves. An app that places the listener with `audio.setListener` calls it as the event [`originShifted`](events.md#3d-nodes) tells it, as [large worlds](../3d/world-cells.md) explain. An offset that is not finite raises `The offset of the origin of the audio must be a vector of three finite numbers.`

```lua
events.on('originShifted', function(event)
    audio.shiftOrigin(event.offset)
end, {owner = self})
```

#### audio.listener()

Returns the listener as a table with `position`, `forward`, `up` and `velocity`.

```lua
local audio = require('haylen.audio')

local listener = audio.listener()
print(listener.position.x, listener.position.y)
```

#### audio.setSpatialization(settings)

Changes how the positional voices of one space sound. It changes the keys that `settings` names in the settings of the space and keeps the others. Every distance and speed is in the units of the space.

| Key | Type | Plane | World | Meaning |
| --- | --- | --- | --- | --- |
| `space` | string | — | — | The space whose settings change, `'plane'` for a 2D scene or `'world'` for a 3D scene. It is required. |
| `model` | string | `'linear'` | `'inverse'` | How the volume falls with distance: `'linear'`, `'inverse'` or `'exponential'`. |
| `minDistance` | number | `100` | `1` | Within this distance a voice plays at full volume. |
| `maxDistance` | number | `1500` | `500` | The distance where the fade stops. With `'linear'` and a `rolloff` of `1`, a voice is silent there. |
| `rolloff` | number | `1` | `1` | How fast the volume falls between the two distances. |
| `panDistance` | number | `1500` | `1` | On the plane, a voice this far to the side of the listener, or farther, plays only on that side. In the world, a voice pans by its direction once it is this far away, and closer voices move toward the center. |
| `doppler` | number | `0` | `1` | How strongly motion shifts the pitch. The value `0` turns the Doppler effect off. The pitch stays within two octaves up or down. |
| `speedOfSound` | number | `3430` | `343` | The speed of sound in units per second: 343 meters per second, at 10 units per meter on the plane. |
| `airAbsorption` | number | `0` | `0.05` | How many decibels of its highs above 5000 hertz a voice loses to the air in every unit of distance past `minDistance`, up to `maxDistance`. The value `0` keeps the highs at every distance. |

These errors can happen:

- An unknown key raises `Unknown option "<key>".`.
- A table without `space` raises `The function "audio.setSpatialization" needs the option "space", "plane" for a 2D scene or "world" for a 3D scene.`.
- A value that is not finite raises `Audio needs a finite spatialization setting.`.
- Distances outside `0 <= minDistance < maxDistance` raise `Audio attenuation needs 0 <= minimum distance < maximum distance.`.
- A `minDistance` of `0` with `'inverse'` or `'exponential'` raises `The inverse and exponential audio models need a minimum distance above 0.`.
- A negative `rolloff`, `doppler` or `airAbsorption` raises `The audio rolloff, Doppler factor and air absorption cannot be negative.`.
- A `panDistance` or `speedOfSound` of `0` or less raises `The audio pan distance and speed of sound must be positive.`.

```lua
local audio = require('haylen.audio')

audio.setSpatialization({space = 'plane', model = 'inverse', minDistance = 50, maxDistance = 1000, rolloff = 1.5})
audio.setSpatialization({space = 'plane', doppler = 1, speedOfSound = 2000})
audio.setSpatialization({space = 'world', model = 'exponential', minDistance = 2, rolloff = 1.5})
```

#### audio.spatialization(space)

Returns every key of the settings of the space, `'plane'` or `'world'`, in one table with its `space`, so `audio.setSpatialization` takes it back. Another name raises an error.

```lua
local audio = require('haylen.audio')

local settings = audio.spatialization('world')
print(settings.model, settings.minDistance, settings.maxDistance, settings.doppler)
```

#### audio.distanceGain(distance, space)

Returns the volume that the fade model of the space, `'plane'` or `'world'`, gives a voice at the `distance` from the listener, such as for a chart of the fade.

```lua
local audio = require('haylen.audio')

for distance = 0, 50, 10 do
    print(distance, audio.distanceGain(distance, 'world'))
end
```

#### The sound3d component

The `sound3d` component of a [3D node](nodes3d.md#components-of-a-node) plays a sound from the world position of its node, facing the `-z` of the node with its [cone](#cones), after the scenes update. It plays while its node is on and `playing` is `true`, from `startAt` each time it begins, and a sound that does not loop plays once until it begins again. Setting `playing` to `false` and back to `true` begins it again, and so does a change of `sound`, `bus` or `loop`, and a change of `volume` or `pitch` reaches the voice that plays. The voice plays in the world with its settings, so it fades, pans, muffles and shifts in pitch as every positional voice does. The engine registers it when the app has audio.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sound` | string | `''` | The package path of the sound, empty for silence. |
| `bus` | string | `'sfx'` | The name of the bus that the sound plays on. |
| `volume` | number | `1` | The volume of the voice. |
| `pitch` | number | `1` | The pitch of the voice. |
| `loop` | boolean | `true` | Whether the sound starts over at its end. |
| `playing` | boolean | `true` | Whether the sound plays while its node is on. |
| `startAt` | number | `0` | Seconds into the sound where it begins, which a change reaches the next time it begins. A sound that loops wraps the time around its end, and one that does not plays nothing past its end. |
| `innerAngle`, `outerAngle`, `outerGain`, `outerHighGain` | number | every direction | The cone of the voice, as [cones](#cones) describes. |
| `doppler` | boolean | `true` | Whether the mixer measures the speed of the node for the Doppler effect. |

A sound that begins while an [interruption](#audiointerrupted) holds the audio plays unheard, as every voice that starts then does, and a sound whose node or component goes away stops with the short fade that keeps a stop from clicking.

A bus that does not exist raises `The audio bus "<bus>" of a "sound3d" component does not exist. Add the bus first or name another one.`, and values that a play or a cone refuses raise the errors of [`audio.play`](#audioplaysound-options) and of the [emitter](#voiceemitter).

#### The listener3d component

The `listener3d` component of a 3D node places the listener of the audio at the world position of its node after the scenes update, facing the `-z` of the node with its `+y` up, as a camera faces. A tree places the listener from one node in a frame, the first whose listener is on. The engine registers it when the app has audio.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `doppler` | boolean | `true` | Whether the listener measures the speed of its node for the Doppler effect. |

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
tree:add({name = 'player', position = {0, 1.7, 0}, components = {listener3d = {}}})
local radio = tree:add({name = 'radio', position = {3, 1, -4}, components = {sound3d = {sound = 'audio/radio.ogg', innerAngle = math.pi / 2, outerAngle = math.pi, outerHighGain = 0.3}}})
radio:component('sound3d'):set('volume', 0.5)
```

### Binaural sound

On headphones, a positional voice can sound from around, above and below the listener instead of from the left or the right speaker. The engine plays it through the responses of the ears of a head, one impulse response for each ear and each direction, which turn the sound the way the head, the outer ears and the shoulders turn a sound from that direction: the far ear hears it later and duller, and notches in the highs tell above from below and front from back. The [spatial audio guide](../audio/spatial.md#binaural-sound) explains how it works.

The panning model of a voice decides how it sounds from its place. A voice takes it from the `panningModel` of `audio.play` or of the voice, and otherwise from its bus and the buses above it.

| Model | Meaning |
| --- | --- |
| `'inherit'` | Takes the model of the bus, and `'auto'` at `master`. |
| `'auto'` | Plays binaural while headphones play the mix, as the platform reports, and pans to the speakers otherwise. |
| `'speakers'` | Pans to the speakers of the layout. |
| `'hrtf'` | Plays binaural on a stereo output, also without headphones. |

Only a positional voice on a stereo output plays binaural, and a surround layout always pans to its speakers. At most 16 voices play binaural at once, the loudest by their volume and their distance, and the others that ask for it play as a balance of the ears until they become loud enough. A voice that starts playing binaural takes one block of 64 frames more before it reaches the output, and its place changes without a click.

The engine generates the responses of an average head at the sample rate of the audio the first time a voice plays binaural, so no file is needed. An app or a plugin gives the voices other responses, such as a set that a person measured, with [`audio.setHrtfSet`](#audiosethrtfsetset). A set that ships with the app is a `.hrtf` file of its content, which [`assets.load`](assets.md) reads as the asset type `hrtfSet` into an [`HrtfSet`](#hrtfset), and the [spatial audio guide](../audio/spatial.md#binaural-sound) describes the format of the file.

#### audio.headphones()

Returns whether headphones play the mix, as the platform reports it: `'connected'`, `'disconnected'` or `'unknown'` where the platform does not name the kind of the device that plays, such as a Bluetooth output on most platforms, and on the web. The engine asks again whenever the route changes and whenever the app becomes active, and the [spatial audio guide](../audio/spatial.md#binaural-sound) lists how each platform tells it.

```lua
local audio = require('haylen.audio')

if audio.headphones() == 'connected' then
    print('The positional voices play around the head.')
end
```

#### audio.newHrtfSet(options)

Makes an [`HrtfSet`](#hrtfset) from the impulse responses of the ears, one for each direction around the head.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | integer | the sample rate of the audio | The sample rate of the responses in hertz, from `8000` to `384000`. Only a set at the sample rate of the audio plays. |
| `responses` | list | required | The responses, from 1 to 16384, each a table with the keys below. |

| Key of a response | Type | Default | Meaning |
| --- | --- | --- | --- |
| `azimuth` | number | `0` | The direction around the head in radians, `0` ahead and growing to the right. |
| `elevation` | number | `0` | The direction above the horizon in radians, `0` level with the ears and `math.pi / 2` straight up. |
| `left`, `right` | list or `FloatBuffer` | required | The samples of the impulse response of each ear, from 1 to 2048, the same count in both ears and in every response. |

The set keeps the delay before the sound reaches each ear apart from the rest of the response, and a direction between the measured ones blends the three nearest responses and their delays. It scales every response so that a sound straight ahead plays as loud in each ear as the sound itself.

```lua
local audio = require('haylen.audio')

-- A head that hears each side louder and two samples earlier in the near ear.
local head = audio.newHrtfSet({responses = {
    {azimuth = -math.pi / 2, left = {1, 0.5, 0, 0}, right = {0, 0, 0.3, 0.15}},
    {azimuth = math.pi / 2, left = {0, 0, 0.3, 0.15}, right = {1, 0.5, 0, 0}},
}})
print(head.sampleRate, head.length, head.responseCount)
```

#### audio.setHrtfSet(set)

Gives the binaural voices the responses of an [`HrtfSet`](#hrtfset), which the voices that start playing binaural from then on play, while the voices that play keep theirs. The value `nil` goes back to the head that the engine generates.

```lua
local audio = require('haylen.audio')

local head = audio.newHrtfSet({responses = {{left = {1, 0.5}, right = {0.5, 1}}}})
audio.setHrtfSet(head)
print(audio.hrtfSet() == head) -- true
audio.setHrtfSet(nil)
```

#### audio.hrtfSet()

Returns the [`HrtfSet`](#hrtfset) that the binaural voices play, read again from the responses that the mixer keeps, or `nil` while they play the head that the engine generates.

```lua
local audio = require('haylen.audio')

print(audio.hrtfSet()) -- nil
```

### Acoustics

The occlusion and the sends of a voice are members of [`Voice`](#voice), and zones are areas that change the positional voices inside them. The [spatial audio guide](../audio/spatial.md#acoustics) explains how occlusion, sends, zones and early reflections work together.

#### audio.addZone(options)

Adds a zone and returns its [`AudioZone`](#audiozone). The mixer places the voices in it from the next frame.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `space` | string | the space of `center` or `halfExtents` | The space of the zone, `'plane'` for a 2D scene or `'world'` for a 3D scene, which only a zone without `center` and `halfExtents` needs. |
| `shape` | string | `'box'` | The shape of the zone, `'box'` or `'sphere'`. |
| `center` | `Vec3` or `Vec2` | the origin | The center of the zone, a `Vec2` on the plane and a `Vec3` in the world. |
| `halfExtents` | `Vec3` or `Vec2` | `1` along each axis | Half the size of a box along each of its axes, a `Vec2` on the plane and a `Vec3` in the world. |
| `radius` | number | `1` | The radius of a sphere. |
| `rotation` | `Quat` | no turn | The turn of a box around its center. |
| `blend` | number | `0` | The distance inside the edge over which the send grows to its level. |
| `bus` | string | none | The bus that the voices inside play on instead of their own. |
| `reverbBus` | string | none | The bus that the voices inside send to. |
| `send` | number | `1` | The level of the send to `reverbBus`, from `0` to `1`. |
| `priority` | integer | `0` | The zone of the highest priority wins where zones overlap, the one added last among equals. |
| `owner` | table or userdata | the default owner | The owner that the zone ends with, such as a scene. |

A zone that nothing places in a space raises `An audio zone needs a "center", whose type tells its space, or the option "space", "plane" for a 2D scene or "world" for a 3D scene.`, and one whose keys disagree raises `An audio zone lies in two spaces: its "center" tells "plane" and its "halfExtents" tells "world". A place of "x" and "y" lies on the "plane" of a 2D scene and one with "z" too in the "world" of a 3D scene.`. A zone needs `bus`, `reverbBus` or both, or it raises `An audio zone needs a bus to route its voices to, a reverb bus to send them to, or both.`. A box without size or a sphere without radius raises `An audio zone needs a box with half extents above 0 or a sphere with a radius above 0.`, a blend below `0` or a rotation that is not finite raises `An audio zone needs a finite blend of 0 or more and a finite rotation.`, and a `send` out of range raises `Audio needs a zone send from 0 to 1.`.

```lua
local audio = require('haylen.audio')

audio.addBus('garage')
audio.addBusEffect('garage', audio.newEffect('earlyReflections', {roomSize = 6, wet = 0.8, dry = 0}))
local garage = audio.addZone({shape = 'box', center = {10, 1.5, 0}, halfExtents = {4, 1.5, 3}, reverbBus = 'garage', blend = 1})
print(garage.shape, garage.reverbBus)
```

### Audio output

The output is the audio device that plays the mix. These functions tell its format and its state. The [audio guide](../audio/audio.md#without-an-audio-output) explains what happens when there is no output.

#### audio.sampleRate()

Returns the sample rate of the output in hertz, `48000` by default.

```lua
local audio = require('haylen.audio')

print(audio.sampleRate()) -- 48000
```

#### audio.channels()

Returns the number of channels of the mix, `2` on a stereo output.

```lua
local audio = require('haylen.audio')

print(audio.channels()) -- 2
```

#### audio.channelLayout()

Returns the speakers that the mix plays to, as a table with two keys. The [audio guide](../audio/audio.md#speakers-and-channel-layouts) explains how the key `audio.channels` of `haylen.json` picks the layout.

| Key | Type | Meaning |
| --- | --- | --- |
| `kind` | string or `nil` | The name of the layout, `'mono'`, `'stereo'`, `'quad'`, `'surround51'` or `'surround71'`, or `nil` for another layout that the output reports. |
| `speakers` | list | The speaker of each channel in order: `'mono'`, `'frontLeft'`, `'frontRight'`, `'frontCenter'`, `'lowFrequency'`, `'backLeft'`, `'backRight'`, `'backCenter'`, `'sideLeft'`, `'sideRight'` or `'other'` for a speaker without a place around the listener. |

```lua
local audio = require('haylen.audio')

local layout = audio.channelLayout()
print(layout.kind, #layout.speakers) -- surround51 6
```

#### audio.hasDevice()

Returns `true` when the mixer plays in real time for an audio device. That is the case in the player and in every app, even while the device is unavailable. The headless engine of tests and tools mixes without a device and returns `false`.

```lua
local audio = require('haylen.audio')

if not audio.hasDevice() then
    print('This is the headless engine, so nothing is heard.')
end
```

#### audio.outputAvailable()

Returns `true` while the mix reaches an audio device. It returns `false` in these cases:

- While the system still opens the device, which `audio.outputOpening()` tells.
- While the system refuses the device, such as on a computer without one or while another app holds the iOS audio session.
- On a web page served over plain `http`, where browsers offer no `AudioWorklet`.
- In the headless engine.

The app runs all the same. Voices, music, fades and positional audio go on in real time without sound. The log writes one warning with the reason, and the engine tries to open the output again whenever the app becomes active or an interruption ends.

```lua
local audio = require('haylen.audio')

if audio.hasDevice() and not audio.outputAvailable() then
    print('The sound is off until this device offers an audio output.')
end
```

#### audio.outputState()

Returns what the output does now.

| State | Meaning |
| --- | --- |
| `'running'` | The output plays, or [rests](../audio/audio.md#loudness-and-latency) until the next sound while the app plays nothing. |
| `'locked'` | A browser waits for the first tap, click or key on the page before it plays, so an app can show a hint to turn the sound on. The event `audioUnlocked` tells when it plays. |
| `'suspended'` | The app is in the background, or an interruption holds the sound. |
| `'unavailable'` | There is no output, as [`audio.outputAvailable`](#audiooutputavailable) tells. |

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

if audio.outputState() == 'locked' then
    print('Tap to turn the sound on.')
end
events.on('audioUnlocked', function()
    print('The sound is on.')
end)
```

#### audio.outputLatency()

Returns the seconds of sound that the buffers of the device hold between the mix and the speaker, or `0` without an output. The key `audio.latency` of `haylen.json` trades this delay for power:

- `'low'` asks for short buffers and, on Android, the low latency mode of AAudio, and the output never [rests](../audio/audio.md#loudness-and-latency).
- `'balanced'`, the default, keeps the default of the platform.
- `'powerSaving'` asks for long buffers, which wake the processor less often.

Browsers keep the output of the page 50 milliseconds ahead of the speaker, whatever the key says, and [up to 200 milliseconds](../audio/audio.md#the-browser) while the app has longer frames.

```lua
local audio = require('haylen.audio')

print(string.format('The output latency is %.1f milliseconds.', audio.outputLatency() * 1000))
```

#### audio.outputOpening()

Returns `true` while the system opens the audio device. The engine opens it on a thread of its own when the app starts and whenever it opens it again. The app plays sound from the first frame after the device opened, so a slow device never holds the frames back. A device that does not answer within 3 seconds of frames makes the log write one warning, and the log tells again when the device opens. Browsers open the output of the page at once, so it is never opening there.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

events.on('appActive', function()
    if audio.outputOpening() then
        print('The sound starts as soon as the device answers.')
    end
end)
```

#### audio.outputMuted()

Returns `true` while the engine silences the output. It does so while the [cover](../core/lifecycle.md#covered-by-native-ui) of a plugin lasts, and while the app is not active when the lifecycle option `muteOnFocusLoss` is on. This silence comes after every bus. So `audio.busMuted` still reports the mutes the app set, which the app can change and save meanwhile.

```lua
local audio = require('haylen.audio')

print(audio.outputMuted())
```

#### audio.restartOutput()

Opens the audio device again. The engine does this itself when the system resets its audio services, such as the media services of iOS. The voices go on and play from the first frame after the device opened. A device that is still opening goes on opening instead.

```lua
local audio = require('haylen.audio')

audio.restartOutput()
```

#### audio.setBackground(enabled)

Turns on or off whether the sound keeps playing while the app is in the background, as the [audio guide](../audio/audio.md#playing-in-the-background) describes. It starts on when the app declared to the system that it plays in the background, and on every platform that keeps every app running there, and only such an app may turn it on. Turning it on in another app raises `The app plays in the background only when it declares that to the system, with the mode "audio" of "UIBackgroundModes" in its "Info.plist" on Apple platforms and a service of the type "mediaPlayback" in its manifest on Android, which a plugin that plays in the background brings.`. An app in the background follows the change at once. Its output stops when the sound may no longer play there, and plays again when a voice plays.

```lua
local audio = require('haylen.audio')
local events = require('haylen.events')

-- The radio of the game plays on in the background, and the rest of its sound stops there.
events.on('radioOpened', function() audio.setBackground(true) end)
events.on('radioClosed', function() audio.setBackground(false) end)
print(audio.background())
```

#### audio.background()

Returns whether the sound keeps playing while the app is in the background, as the declaration of the app to the system and [`audio.setBackground`](#audiosetbackgroundenabled) set it.

```lua
local audio = require('haylen.audio')

print(audio.background() and 'The music plays on in the background.' or 'The music stops in the background.')
```

#### audio.interrupted()

Returns `true` while the system holds the audio, such as during a phone call, an alarm or Siri, or while another Android app has the audio focus. The engine pauses the voices that play when it begins, while a voice that starts later [plays unheard](../audio/audio.md#playing-on-without-sound) and ends in its time, and publishes the [events](#events). An interruption that ends while the system still refuses the audio ends all the same, and the app goes on without an output, as `audio.outputAvailable()` tells.

```lua
local audio = require('haylen.audio')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if audio.interrupted() ~= self.wasInterrupted then
            self.wasInterrupted = audio.interrupted()
            print(self.wasInterrupted and 'The sound comes back when the call ends.' or 'The sound is back.')
        end
    end,
})
```

#### audio.endInterruptionAsync(options)

Asks the system for the sound that an interruption took, and returns a promise. Call it when the person asks to hear the app, such as at a play button or at the play of the lock screen, and never by yourself in `audioInterrupted`, as [asking for the sound](../audio/audio.md#asking-for-the-sound) explains.

- The promise resolves without a value once the system gave the sound, after the voices play on and `audioResumed` was published. It resolves at once when nothing interrupts the app.
- It rejects with the code `denied` and the reason while the system keeps the sound, such as during a phone call. The interruption then goes on, and its end resumes the voices as always.
- It rejects with the code `unsupported` and the reason when the audio session of a plugin or a port takes no such request.
- It rejects with the code `cancelled` when its owner ended or its cancellation came first, while the request to the system goes on.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local audio = require('haylen.audio')

async.spawn(function()
    local _, refusal = audio.endInterruptionAsync():await()
    print(refusal or 'The music plays on.')
end)
```

### Audio session

The audio session decides what the silent switch and other apps do while the app plays. It combines the requests of their owners, the session of `haylen.json` while a voice of a bus that holds the session plays and the requests of scripts and plugins, as the [audio guide](../audio/audio.md#the-audio-session) explains.

#### audio.addSessionRequest(request, options)

Adds a request to the audio session and returns a [`Connection`](signal.md#connection) whose `disconnect` ends it. The request also ends with its owner. The fields of `request` are all optional:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `category` | string | `'ambient'` | The category, `'ambient'`, `'soloAmbient'` or `'playback'`, where the strongest of the requests wins. |
| `mixWithOthers` | boolean | `false` | Whether a `'playback'` request lets the sound of other apps play along. The session mixes only while every request mixes. |
| `record` | boolean | `false` | Whether the session takes the microphone, which wins over every category. |
| `voice` | boolean | `false` | Whether the session tunes the input and the output for a call. |
| `yield` | string | `'none'` | How the mixer of the app yields while the request lasts: `'none'`, `'duck'`, which lowers the whole mix to a quarter of its volume, or `'pause'`, which holds every voice. The strongest yield of the requests wins. |

The options take `owner`, the owner of the request, which is the [default owner](events.md#owners) without one. Keep the request of something that plays while an interruption lasts, as [asking for the sound](../audio/audio.md#asking-for-the-sound) explains.

```lua
local audio = require('haylen.audio')

local call = audio.addSessionRequest({category = 'playback', record = true, voice = true, yield = 'duck'}, {owner = self})
call:disconnect()
```

#### audio.session()

Returns the combined session as a table with `active`, `category`, `record`, `voice`, `mixWithOthers` and `yield`. A session without a request that counts is inactive, in the category `'ambient'`, and mixes with other apps.

```lua
local audio = require('haylen.audio')

local session = audio.session()
print(session.active, session.category, session.yield)
```

#### audio.setBusSession(bus, session)

Sets whether the voices of a bus hold the audio session while they play, `'hold'` or `'leave'`. Every bus holds it by default, and a bus that leaves it plays without making the request of `haylen.json` count, such as the clicks of the interface.

```lua
local audio = require('haylen.audio')

audio.setBusSession('ui', 'leave')
```

#### audio.busSession(bus)

Returns `'hold'` or `'leave'` for a bus, as `audio.setBusSession` set it.

```lua
local audio = require('haylen.audio')

print(audio.busSession('music')) -- hold
```

### Audio input

The audio input is the microphone of the device, which a plugin of the microphone provides with its permission, as the [audio guide](../audio/audio.md#recording-the-microphone) explains.

#### audio.openInput(options)

Opens a recording of the audio input and returns an [`AudioCapture`](#audiocapture). The audio session records while it is open. The table `options` is optional and takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | integer | `0` | The samples of each second, or `0` for the rate of the input. |
| `channels` | integer | `0` | The channels of each frame, or `0` for the channels of the input. |
| `processing` | string | `'none'` | What the input does to the samples, `'none'` or `'voice'`, which cancels the echo of the speakers and lowers the noise around a voice for a call, and makes the session a call. |
| `seconds` | number | `1` | The seconds of samples that the stream holds between two reads, more than 0 and at most 60. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Closes the input when the owner ends. |

```lua
local audio = require('haylen.audio')

local input = audio.openInput({processing = 'voice'})
```

### Recording the mix

A tap hears the mix of the master bus as the output plays it, at the sample rate and in the channels of the mixer, such as to record the sound of the app together with a capture of its screen or to send it to a plugin. A mix that takes another [channel layout](../audio/audio.md#speakers-and-channel-layouts) closes its open taps, and `tap.closed` then reads `true`. The [audio guide](../audio/audio.md#recording-the-mix) explains how a tap works.

#### audio.openTap(options)

Opens a tap and returns its [`AudioTap`](#audiotap). It hears every frame that the mix, or one bus of it, makes from then on, until it closes. The options are:

| Option | Default | Meaning |
| --- | --- | --- |
| `seconds` | `1` | The seconds of mix that the tap holds between two reads, more than `0` and at most `60`. A tap that holds no more room drops the newest frames and counts them in `dropped`. |
| `bus` | the whole mix | The name of the bus that the tap hears alone, such as `'music'`, after its volume, its mute and its effects. The tap closes once the bus is removed. The bus `'master'` is the mix that the output plays. |
| `owner` | the default owner | The owner that the tap ends with, such as a scene. |

At most 8 taps are open at once. Another one raises `The audio has as many taps open as it holds. Close a tap before opening another one.`.

```lua
local audio = require('haylen.audio')
local scene = require('haylen.scene')

-- Records the sound of the scene, and makes a sound of the recording when the scene ends.
scene.push({
    enter = function(self)
        self.tap = audio.openTap({seconds = 0.5, owner = self})
        self.parts = {}
    end,
    update = function(self, dt)
        self.parts[#self.parts + 1] = self.tap:read()
    end,
    exit = function(self)
        local samples = table.concat(self.parts) .. self.tap:read()
        lastTake = audio.newSound(samples, {format = 'float32', sampleRate = self.tap.sampleRate, channels = self.tap.channels})
    end,
})
```

## Sound

A `Sound`, named `haylen.Sound` in messages, is the audio data of a file. The functions `assets.load` and `assets.loadAsync` of [`haylen.assets`](assets.md) return one for a sound file, and [`audio.newSound`](#audionewsoundbytes-options) makes one from bytes. Two handles of the same loaded sound compare equal with `==`. Every property is read-only, and reading a member that a sound does not have raises `The type "haylen.Sound" has no member "<name>".`.

| Property | Type | Meaning |
| --- | --- | --- |
| `duration` | number | The length in seconds. |
| `channels` | integer | The channels of the file, `1` for mono and `2` for stereo. |
| `sampleRate` | integer | The sample rate of the file in hertz. |
| `frameCount` | integer | The length in frames, one sample for every channel. |
| `streamed` | boolean | `true` when the sound streams, from the `stream` option of assets or of `audio.newSound`. |
| `seekable` | boolean | `false` for the sound of a live source of [`audio.openSoundAsync`](#audioopensoundasyncaddress-options), whose voices take no `time`, no `startAt` and no loop region, and `true` for every other sound. |

```lua
local assets = require('haylen.assets')

local hit = assets.load('sfx/hit.wav')
print(hit.duration, hit.channels, hit.sampleRate, hit.frameCount, hit.streamed)
```

### sound:waveformAsync(columns, options)

Returns a promise of the waveform of the sound, its outline for drawing it, such as in an editor or a player. The time of the sound splits into `columns` equal columns, from 1 to 65536, and each column holds the lowest and the highest sample of every channel in it, from -1 to 1 where the sound does not clip. The promise resolves with a table of two lists, `low` and `high`, with one number for each column. A column that no frame falls in, in a sound shorter than its columns, holds 0. The measure reads the whole sound on worker threads, a streamed sound from its file in ranges, so a long sound never holds a frame. The [`soundView`](ui.md#media) of `haylen.ui` draws this waveform as it plays the sound.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A count of columns outside 1 to 65536 raises `A waveform takes from 1 to 65536 columns.`, and a streamed file that does not decode rejects the promise with its message.

```lua
local assets = require('haylen.assets')
local async = require('async')

local song = assets.load('music/theme.ogg', 'sound', {stream = true})
async.spawn(function()
    local waveform = song:waveformAsync(256):await()
    print(#waveform.low, waveform.low[1], waveform.high[1])
end)
```

## Voice

A `Voice`, named `haylen.Voice` in messages, is the handle of one playback that [`audio.play`](#audioplaysound-options), [`audio.playMusic`](#audioplaymusicsound-options) and the `play` of an [`AudioStream`](#audiostream) return. The handle stays valid once the voice ended: its properties then read `0`, `false`, `'inherit'`, `nil` or an empty list, and its setters and methods do nothing, so an app never has to check a voice before it stops it. Two handles of the same voice compare equal with `==`. Reading a member that a voice does not have raises `The type "haylen.Voice" has no member "<name>".`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `id` | integer | read | The number of the voice, which no other voice of the app takes. |
| `volume` | number | read and write | The volume of the voice, where `1` is the level of the file. A volume that is not finite raises `Audio needs a finite volume.`. |
| `pitch` | number | read and write | The pitch and speed, with the random part that `pitchVariation` picked. It leaves out the Doppler shift of [positional audio](#positional-audio). A pitch that is not a finite number above `0` raises `Audio needs a finite pitch above 0.`. |
| `pan` | number | read and write | The stereo position, from `-1` on the left to `1` on the right. A positional voice adds the pan of its place to this value. A pan that is not finite raises `Audio needs a finite pan.`. |
| `lowFrequencySend` | number | read and write | The share of the voice, from `0` to `1`, that the low-frequency channel plays. A share outside `0` to `1` raises `Audio needs a low-frequency send from 0 to 1.`. |
| `position` | `Vec2` or `Vec3` | read and write | The place of a positional voice, or `nil` for a voice that is not positional. See [`voice.position`](#voiceposition). |
| `occlusion` | table | read and write | What blocks a positional voice. See [`voice.occlusion`](#voiceocclusion). |
| `bus` | string | read and write | The bus that the voice plays on now, which a zone may have chosen, or `nil` once the voice ended. Writing it moves the voice to the bus and ends its send to that bus. |
| `emitter` | table | read and write | The whole emitter of a positional voice, or `nil` for a voice that is not positional. See [`voice.emitter`](#voiceemitter). |
| `time` | number | read and write | The time that the voice plays at, in seconds from the start of the sound. See [`voice.time`](#voicetime). |
| `paused` | boolean | read | `true` while the app holds the voice with `voice:pause()`. The game pause, `audio.pauseAll` and interruptions do not count, because they hold the voice for reasons of their own. |
| `active` | boolean | read | `true` while the voice plays or is paused. It is `false` once the voice ended or was stopped, even while `voice:stop` still fades it out. |
| `processMode` | string | read | The process mode that the voice was played with, `'inherit'` unless `audio.play` named another. |
| `panningModel` | string | read and write | How a positional voice sounds from its place, `'inherit'` unless `audio.play` or the app named another. See [binaural sound](#binaural-sound). |
| `spatialMix` | table | read | What the place of a positional voice does to it, or `nil` for a voice that is not positional. See [`voice.spatialMix`](#voicespatialmix). |
| `effects` | list | read | The [effects](#effects) of the voice in order. Each value compares equal with `==` to the effect that was added. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local scene = require('haylen.scene')

local motor = audio.play(assets.load('sfx/motor.wav'), {loop = true, volume = 0.5})
local intro = audio.play(assets.load('sfx/intro.wav'))
local speed = 0

scene.push({
    update = function(self, dt)
        speed = math.min(1, speed + dt * 0.2)
        motor.pitch = 0.8 + speed
        if not self.done and not intro.active then
            self.done = true
            print('The intro finished.')
        end
    end,
})
```

### voice:stop(options)

Stops the voice. The table `options` is optional and takes `fadeOut`, the seconds of a fade out, `0` by default. A fade of `0` still ramps the voice down over 5 milliseconds, so it never clicks, and the effects of the voice stay with it until the ramp ends. An unknown key raises `Unknown option "<key>".`. A fade below `0`, longer than a day or not a number raises `Audio needs a fade from 0 to 86400 seconds.`, as every fade of this module does.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local motor = audio.play(assets.load('sfx/engine.wav'), {loop = true})
motor:stop({fadeOut = 0.5})
```

### voice:pause()

Pauses the voice for the app. A paused voice keeps its [`time`](#voicetime) and still counts as active, and [`voice:play()`](#voiceplay) goes on from there.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local rain = audio.play(assets.load('sfx/rain.ogg'), {bus = 'ambience', loop = true})
rain:pause()
```

### voice:play()

Plays on after `voice:pause()`. The voice goes on from where it stopped, unless another reason still holds it, such as the game pause.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true})
radio:pause()
audio.pauseAll()
audio.resumeAll()
print(radio.paused) -- true
radio:play()
```

### voice:addEffect(effect)

Adds `effect` at the end of the chain of the voice, before its bus. An effect that still processes another bus or voice, or still rings out after its voice ended, raises `The audio effect already processes another bus or voice.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local voice = audio.play(assets.load('voice/line-01.ogg'))
voice:addEffect(audio.newEffect('bandpass', {cutoff = 1500, q = 1.5}))
```

### voice:removeEffect(effect)

Removes `effect` from the chain of the voice. An effect that is not on the voice does nothing.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.newEffect('highpass', {cutoff = 600})
local voice = audio.play(assets.load('voice/line-01.ogg'), {effects = {radio}})
voice:removeEffect(radio)
print(#voice.effects) -- 0
```

### voice:setSend(bus, level)

Sends the voice to `bus` at `level`, from `0` to `1`, besides its own bus, such as to a bus whose effects hold a reverb. A level of `0` ends the send. A send to the bus that the voice plays on raises `A voice sends to a bus other than its own.`, and a level out of range raises `Audio needs a send level from 0 to 1.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.addBus('hall')
local voice = audio.play(assets.load('sfx/bell.ogg'), {loop = true})
voice:setSend('hall', 0.3)
```

### voice:send(bus)

Returns the level that the voice sends to `bus` at, or `0` without a send.

```lua
print(voice:send('hall')) -- 0.3
```

### Properties

#### voice.position

The place of a positional voice. A `Vec2`, or a table with `x` and `y`, moves the voice on the plane of a 2D scene, in the units of its world. A `Vec3`, or a table with `z` too, moves it in the world of a 3D scene, in meters. Either makes the voice positional, and the voice keeps its `velocity`, `direction` and `cone`. Reading it returns a `Vec2` on the plane, a `Vec3` in the world, or `nil` for a voice that is not positional. The engine updates the volume, pan and pitch of positional voices every frame.

A coordinate that is not finite raises `Audio needs a finite position.`. Another value raises `The position of a voice is a "Vec2" on the plane of a 2D scene or a "Vec3" in the world of a 3D scene.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')
local scene = require('haylen.scene')

local buzz = audio.play(assets.load('sfx/bee.wav'), {loop = true, x = 0, y = 0})
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        buzz.position = m.vec2(math.cos(time) * 300, math.sin(time) * 150)
    end,
})

local hum = audio.play(assets.load('sfx/hum.wav'), {loop = true, position = {0, 1, -3}})
hum.position = m.vec3(1, 1, -3)
```

#### voice.occlusion

What lies between a positional voice and the listener, as a table of two shares from `0` to `1`: `direct` lowers what the listener hears straight from the voice and muffles its highs more, and `reverb` lowers its sends. Writing a table sets both, and a key that it leaves out blocks nothing. A voice that is not positional raises `Only a positional voice takes occlusion. Give the voice a position or an emitter first.`, a share out of range raises `Audio needs a direct occlusion from 0 to 1.` or `Audio needs a reverb occlusion from 0 to 1.`, and an unknown key raises `Unknown option "<key>".`. A [`SoundOcclusion3D`](physics3d.md#soundocclusion3d) sets it from the bodies of a world.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local tv = audio.play(assets.load('sfx/tv.ogg'), {loop = true, position = {3, 1, -5}})
tv.occlusion = {direct = 0.6, reverb = 0.2}
print(tv.occlusion.direct)
```

#### voice.emitter

The whole emitter of a positional voice, the place it sounds from. Reading it returns a table with `space`, `position`, `direction` and `cone`, and `velocity` and `falloff` when the voice has them of its own, or `nil` for a voice that is not positional. Writing a table gives the voice its whole emitter and makes it positional. The other keys that the table leaves out take their defaults.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `space` | string | the space of `position` | The space of the voice: `'plane'` for a 2D scene or `'world'` for a 3D scene, which only an emitter without `position` needs. |
| `position` | `Vec3` or `Vec2` | the origin | Where the voice sounds from, in the units of its space: a `Vec2` on the plane and a `Vec3` in the world. |
| `velocity` | `Vec3` | measured | How fast the voice moves, in units of its space per second. Without it, the engine measures the velocity from the movement of the voice between frames. |
| `direction` | `Vec3` | `(0, 0, -1)` | The direction that the cone faces. |
| `cone` | table | every direction | The [cone](#cones) of the voice. |
| `falloff` | table | the settings of the space | The [falloff](#falloffs) of the voice. |

These errors can happen:

- An unknown key raises `Unknown option "<key>".`.
- A table without `position` and `space` raises `The emitter of a voice needs a "position", whose type tells its space, or the option "space", "plane" for a 2D scene or "world" for a 3D scene.`.
- A `space` that its `position` contradicts raises `The emitter of a voice lies in two spaces: its "space" tells "plane" and its "position" tells "world". A place of "x" and "y" lies on the "plane" of a 2D scene and one with "z" too in the "world" of a 3D scene.`.
- A `position` or `velocity` that is not finite raises `Audio needs a finite position.` or `Audio needs a finite velocity.`.
- A `direction` that is not finite or has no length raises `The direction of an audio emitter must be finite and not zero.`.
- A cone whose angles do not run `0 <= innerAngle <= outerAngle <= 2 * math.pi`, or whose `outerGain` or `outerHighGain` lies outside `0` to `1`, raises `The cone of an audio emitter needs angles of 0 <= inner <= outer <= a full turn in radians and outer gains from 0 to 1.`.
- A falloff whose distances cannot fade raises the errors of [`audio.setSpatialization`](#audiosetspatializationsettings), and a negative `rolloff` raises `The rolloff of an audio emitter cannot be negative.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true})
radio.emitter = {position = {3, 1, -2}, direction = {-1, 0, 0}, cone = {innerAngle = math.rad(60), outerAngle = math.rad(180), outerGain = 0.2}}
print(radio.emitter.space, radio.emitter.position.x, radio.emitter.cone.outerGain)
```

##### Cones

A cone makes a voice louder in front of it, like a speaker or a horn. Its angles are in radians and span the whole cone, from one side to the other, around the `direction` of the voice. A listener inside `innerAngle` hears the full volume, a listener outside `outerAngle` hears `outerGain` with its highs at `outerHighGain`, so the voice sounds muffled from behind, and a listener between them hears a blend. The default angles are a full turn, `2 * math.pi`, which sounds the same in every direction.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `innerAngle` | number | `2 * math.pi` | The angle of full volume. |
| `outerAngle` | number | `2 * math.pi` | The angle past which the volume is `outerGain`. It is at least `innerAngle`. |
| `outerGain` | number | `0` | The volume outside the outer angle, from `0` to `1`. |
| `outerHighGain` | number | `1` | The gain of the highs above 5000 hertz outside the outer angle, from `0` to `1`, on top of `outerGain`. |

##### Falloffs

A falloff is how one voice fades with its distance from the listener. A voice without one fades by the [settings](#audiosetspatializationsettings) of its space, as every other voice does. A voice with one keeps its own fade when those settings change. The keys that the table leaves out take the settings that the space has at that moment.

| Key | Type | Meaning |
| --- | --- | --- |
| `model` | string | How the voice fades: `'linear'`, `'inverse'` or `'exponential'`. |
| `minDistance` | number | The distance within which the voice plays at its full volume. |
| `maxDistance` | number | The distance where the fade ends. |
| `rolloff` | number | How fast the voice fades. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.play(assets.load('sfx/bell.ogg'), {position = {4, 1, 0}, falloff = {model = 'linear', minDistance = 1, maxDistance = 12}})
```

#### voice.spatialMix

What the place of a positional voice does to it, as the engine worked it out in the last frame, or `nil` for a voice that is not positional. The voice keeps its own volume, pan and pitch on top of these values.

| Key | Type | Meaning |
| --- | --- | --- |
| `gain` | number | The volume of the distance and the cone, from `0`. |
| `pan` | number | The pan of its side, from `-1` on the left to `1` on the right. |
| `pitch` | number | The ratio of the pitch of the Doppler effect. |
| `highGain` | number | The gain of the highs above 5000 hertz that the cone and the air leave, from `0` to `1`. |
| `azimuth` | number | The direction of the voice around the listener in radians, `0` ahead and growing to the right, where a surround layout places it. A voice on the plane stands between the front speakers by its pan. |
| `spread` | number | How evenly a surround layout plays the voice from every speaker, from `0` for a point between two speakers to `1` for every speaker alike, which a voice within the pan distance or right above the listener reaches. |
| `elevation` | number | The direction of the voice above the ears of the listener in radians, `0` level with them and growing upward, which a binaural voice plays from. A voice on the plane is always level. |
| `distance` | number | The distance of the voice from the listener in meters, which a binaural voice nearby plays louder in the near ear by. A voice on the plane measures it through the `speedOfSound` of its settings, at 343 meters per second. |
| `left`, `right` | number | The gain that each ear hears. The pan lowers only the ear away from its side, so a voice on the right keeps its full gain in the right ear. The other ear keeps at least 35 percent of it, unless the platform names speakers as the output. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local voice = audio.play(assets.load('sfx/bird.wav'), {position = {2, 1, -4}})
local mix = voice.spatialMix
print(mix.left, mix.right, mix.pitch)
```

#### voice.time

The time that the voice plays at, in seconds from the start of the sound. Writing it moves the voice, such as when a player drags the progress bar of a song. The time stays between `0` and the length of the sound. A voice that does not loop ends once it reaches the end. A paused voice keeps the new time and plays from it at `voice:play()`.

A time that is not finite raises `Audio needs a finite time.`. The voice of a live audio stream plays its samples as they arrive, so it raises `The voice of a live audio stream cannot move to another time.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local track = audio.playMusic(assets.load('music/album-03.ogg', 'sound', {stream = true}), {loop = false})
track.time = 95
print(track.time)
```

## AudioTap

An `AudioTap`, named `haylen.AudioTap` in messages, is a tap that [`audio.openTap`](#audioopentapoptions) opened. The app reads it once per frame, in one call that takes every frame that arrived since the last read, so the sound never reaches Lua one block at a time.

| Property | Type | Meaning |
| --- | --- | --- |
| `sampleRate` | integer | The sample rate of the mix in hertz. |
| `channels` | integer | The channels of the mix. |
| `available` | integer | The frames that wait for the next read. |
| `dropped` | integer | The frames that the tap dropped because it held no more room. |
| `closed` | boolean | `true` once the tap closed, by `close`, its owner, the end of its bus, the end of the app or a new channel layout of the mix. |

### tap:read(buffer)

Without a buffer, returns every frame that waits as a string of 32-bit float samples, interleaved, the raw samples that [`audio.newSound`](#audionewsoundbytes-options) takes with `format = 'float32'`. With a float buffer of [`haylen.collections`](collections.md), moves as many whole frames as fit into it, interleaved from its first value, and returns how many values it wrote, which allocates nothing. A closed tap keeps the frames that wait in it.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')

local tap = audio.openTap()
local buffer = collections.newFloatBuffer(4096)

-- Measures the loudest sample of the frames that arrived.
local count = tap:read(buffer)
local loudest = 0
for index = 1, count do
    loudest = math.max(loudest, math.abs(buffer[index]))
end
print(loudest)

-- Plays the samples that arrived since as a sound of their own.
local samples = tap:read()
if #samples > 0 then
    audio.play(audio.newSound(samples, {format = 'float32', sampleRate = tap.sampleRate, channels = tap.channels}))
end
```

### tap:close()

Stops the tap. Closing a closed tap does nothing. A tap also closes when its owner ends, and when nothing holds it any longer.

```lua
local audio = require('haylen.audio')

local tap = audio.openTap()
tap:close()
print(tap.closed)
```

## AudioCapture

An `AudioCapture`, named `haylen.AudioCapture` in messages, is a recording that [`audio.openInput`](#audioopeninputoptions) opened.

| Property | Type | Meaning |
| --- | --- | --- |
| `stream` | [`AudioStream`](#audiostream) | The stream that the samples arrive in, which the app reads or plays, and which keeps the samples that arrived once the input closed. |
| `sampleRate` | integer | The sample rate of the recording in hertz. |
| `channels` | integer | The channels of the recording. |
| `failure` | table or `nil` | Why the recording stopped working, as `{code, message, data}`, such as a microphone that the person unplugged or an input that writes samples that are not finite numbers, or `nil` while it works. The `code` is the one of the plugin of the microphone, such as `denied` for a permission that the person took back, or `failed`. |
| `closed` | boolean | `true` once the input closed, by `close`, its owner or the end of the app. |

### input:close()

Stops the recording and ends its request of the audio session. Closing a closed input does nothing.

```lua
local audio = require('haylen.audio')

local input = audio.openInput()
input:close()
print(input.closed) -- true
```

## AudioStream

An `AudioStream`, named `haylen.AudioStream` in messages, plays samples that arrive while it plays. The app makes one with [`audio.newStream`](#audionewstreamoptions) and fills it itself, and the native part of a plugin feeds the one that [`handle:audioStream(name)`](bridge.md#handleaudiostreamname) returns, such as a microphone, a synthesized voice or decoded network audio. The samples wait in a ring, and the stream plays as a voice. The voice resamples the stream to the rate of the mixer. It plays silence where samples have not arrived, and it counts each read that found the ring short as an underrun. It never ends by itself, so `voice:stop()` ends it. Two values of the same stream are equal with `==`.

| Property | Type | Meaning |
| --- | --- | --- |
| `sampleRate` | integer | The sample rate of the stream in hertz. |
| `channels` | integer | The number of channels of the stream. |
| `capacity` | integer | The frames that the ring holds. |
| `buffered` | integer | The frames that wait in the ring for the voice, so `capacity - buffered` is the room for the next push. |
| `underruns` | integer | How many reads of its voices found fewer samples than they needed, since samples started to arrive. |

The properties are read-only.

### stream:push(samples, frames)

Pushes the first `frames` frames of `samples` into the ring and returns how many frames fit. The value `samples` is a float buffer of [`haylen.collections`](collections.md#float-buffers) or a [data view](bridge.md#data-views) of 32-bit floats, interleaved by channel, which the stream reads in place. Without `frames`, it pushes every whole frame of the samples. Frames that do not fit while the ring is full are dropped. Only a stream of `audio.newStream` takes samples from the app, since the ring takes one producer at a time.

- Samples that are neither a float buffer nor a data view raise `An audio stream takes its samples from a float buffer or a data view of floats.`.
- A sample that is not a finite number raises `The samples of an audio stream must be finite numbers, so the stream takes none of these.`.
- More frames than the samples hold raise `The samples hold <whole> whole frames of <channels> channels, so they have no <frames> frames to push.`.
- A stream of a plugin raises `The native part of its plugin pushes the samples of this audio stream, so a script only reads it. Make a stream that a script pushes into with "audio.newStream".`.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')

local stream = audio.newStream({channels = 2, capacity = 2048})
local block = collections.newFloatBuffer(2 * 256)
block:fill(0.1, 1, #block)
print(stream:push(block), stream.buffered)
```

### stream:play(options)

Starts a voice that plays the stream and returns its [`Voice`](#voice). The table `options` takes the options of [`audio.play`](#audioplaysound-options) that suit a live stream: `bus`, `volume`, `pan`, `lowFrequencySend`, `fadeIn`, `x`, `y`, `position`, `velocity`, `direction`, `cone`, `falloff`, `processMode`, `effects` and `panningModel`. Any other key raises `Unknown option "<key>".`. A new voice takes the stream over from the voice that played it before, which plays silence from then on.

### stream:read(buffer)

Copies the newest samples of the stream into a float buffer of [`haylen.collections`](collections.md#float-buffers). The samples are interleaved by channel, in whole frames, oldest first from the first value. The method returns how many values it wrote, which is fewer while less has arrived. It takes what arrived last, also while no voice plays the stream and its full ring drops the new frames, so level meters and waveforms always follow the sound.

```lua
local haylen = require('haylen')
local collections = require('haylen.collections')
local bridge = require('haylen.bridge')
local scene = require('haylen.scene')

local microphone = bridge.plugin('mic-kit')
local samples = collections.newFloatBuffer(1024)

scene.push({
    enter = function(self)
        haylen.spawn(function()
            microphone:callAsync('start'):await()
            self.stream = microphone:audioStream('input')
            self.voice = self.stream:play({bus = 'sfx', volume = 0.8})
            print(self.stream.sampleRate .. ' Hz, ' .. self.stream.channels .. ' channels.')
        end, {owner = self})
    end,
    update = function(self, dt)
        if self.stream then
            local count = self.stream:read(samples)
            local peak = 0
            for index = 1, count do
                peak = math.max(peak, math.abs(samples[index]))
            end
            self.level = peak
            self.dropouts = self.stream.underruns
        end
    end,
    exit = function(self)
        if self.voice then
            self.voice:stop()
        end
    end,
})
```

## AudioZone

An `AudioZone`, named `haylen.AudioZone` in messages, is an area that [`audio.addZone`](#audioaddzoneoptions) added. Its reads return `nil` once it is gone.

| Member | Type | Meaning |
| --- | --- | --- |
| `active` | boolean | Whether the zone still changes voices. Read-only. |
| `shape` | string | The shape of the zone. Read-only. |
| `center` | `Vec3` or `Vec2` | The center of the zone. Read-only. |
| `bus`, `reverbBus` | string | The buses of the zone, or `nil` for one it does not have. Read-only. |
| `zone:set(options)` | | Changes the options that the table names, the options of `audio.addZone` but `owner`, and keeps the rest. A place of the other space needs its `space` with it, so no zone changes its space by a slip. A zone that is gone raises `The audio zone was removed. Add a new zone with "audio.addZone".`. |
| `zone:remove()` | | Removes the zone at once. The voices inside go back to their own buses in the next frame. |

```lua
local audio = require('haylen.audio')

audio.addBus('tunnel')
local tunnel = audio.addZone({shape = 'sphere', center = {0, 0, -40}, radius = 6, bus = 'tunnel'})
tunnel:set({radius = 8})
tunnel:remove()
```

## FilterEffect

A `FilterEffect`, named `haylen.FilterEffect`, is a second-order filter that `audio.newEffect` makes for the kinds `'lowpass'`, `'highpass'`, `'bandpass'`, `'notch'`, `'allpass'`, `'peak'`, `'lowShelf'` and `'highShelf'`. Its parameters are properties that change at any time and that tweens animate.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | the kind | The kind it was made with. Read-only. |
| `cutoff` | number | `1000` | The corner or center frequency in hertz. It must be above `0`. A cutoff at or above half the sample rate acts just below it. |
| `q` | number | `0.7071` | How sharp the filter is. It sets the resonance of the pass and shelf kinds and the width of the band of the others, where larger is narrower. It must be above `0`. |
| `gain` | number | `0` | The decibels that `'peak'`, `'lowShelf'` and `'highShelf'` add or remove, from `-96` to `96`. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | The seconds it keeps sounding after its input falls silent, always `0` for filters. Read-only. |

A cutoff of `0` or less raises `A filter cutoff must be a positive frequency.`. A `q` of `0` or less raises `A filter "q" must be positive.`. A gain out of range raises `A filter gain must be between -96 and 96 decibels.`. Setting the gain of another kind raises `Only peak and shelf filters have a gain.`.

```lua
local audio = require('haylen.audio')
local tween = require('haylen.tween')

local sweep = audio.newEffect('bandpass', {cutoff = 300, q = 4})
audio.addBusEffect('music', sweep)
tween.to(sweep, 2, {cutoff = 3000}, {repeatCount = -1, loopMode = 'pingPong'})
print(sweep.kind, sweep.attached)
```

## Delay

A `Delay`, named `haylen.Delay`, is an echo that `audio.newEffect('delay')` makes. It repeats its input after `time` seconds, and each repeat is `feedback` times as loud as the one before.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `time` | number | `0.25` | The seconds between the input and each repeat, from `0` to `maxTime`. A change glides to the new time, which bends the pitch of the repeats. |
| `maxTime` | number | `1` | The longest time, above `0` and at most `10`. It is set when the delay is made. Read-only. |
| `feedback` | number | `0.4` | The level of each repeat against the one before, at least `0` and below `1`. |
| `wet` | number | `0.5` | The level of the repeats, `0` or more. |
| `dry` | number | `1` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | none | The seconds until the repeats fall 60 decibels below the first one. Read-only. |

A time out of range raises `A delay time must be between 0 and the largest time of the delay.`. A feedback out of range raises `A delay feedback must be at least 0 and below 1.`. A negative level raises `A delay wet level must be 0 or more.` or `A delay dry level must be 0 or more.`. A bad `maxTime` raises `A delay needs a largest time above 0 and up to 10 seconds.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local echo = audio.newEffect('delay', {time = 0.3, maxTime = 1, feedback = 0.4, wet = 0.5})
audio.play(assets.load('sfx/shout.wav'), {effects = {echo}})
echo.time = 0.5
echo.feedback = 0.6
print(echo.maxTime, echo.tail)
```

## Reverb

A `Reverb`, named `haylen.Reverb`, places sound in a room. The function `audio.newEffect('reverb')` makes one with the Freeverb design. Every parameter lies between `0` and `1`, and a value outside raises `A reverb <parameter> must be between 0 and 1.`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `0.5` | The size of the room, which sets how long the reverb lasts. |
| `damping` | number | `0.5` | How much the reverb softens its high frequencies. |
| `width` | number | `1` | The stereo width of the reverb, from mono at `0` to fully spread at `1`. |
| `wet` | number | `0.33` | The level of the reverb. |
| `dry` | number | `1` | The level of the input. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | none | The seconds until the reverb falls 60 decibels. Read-only. |

```lua
local audio = require('haylen.audio')
local tween = require('haylen.tween')

local room = audio.newEffect('reverb', {size = 0.3, wet = 0.2})
audio.addBusEffect('sfx', room)

-- The player walks from a corridor into a hall.
tween.to(room, 1.5, {size = 0.9, wet = 0.45, damping = 0.2, width = 1, dry = 0.9})
print(room.tail)
```

## EarlyReflections

An `EarlyReflections`, named `haylen.EarlyReflections`, plays the first echoes of a room. The function `audio.newEffect('earlyReflections')` makes one. The [spatial audio guide](../audio/spatial.md#early-reflections) explains what the echoes tell the ear.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `roomSize` | number | `10` | The size of the room in meters, from `1` to `100`, which sets when the echoes arrive. Another size raises `Early reflections need a room size from 1 to 100 meters.`. |
| `damping` | number | `0.3` | How much the echoes soften their highs, from `0` to `1`. |
| `wet` | number | `0.4` | The level of the echoes, `0` or more. |
| `dry` | number | `1` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | none | The seconds until the last echo arrives. Read-only. |

```lua
local audio = require('haylen.audio')

local room = audio.newEffect('earlyReflections', {roomSize = 15, damping = 0.5})
audio.addBusEffect('sfx', room)
print(room.tail)
```

## Limiter

A `Limiter`, named `haylen.Limiter`, keeps every sample under its `threshold`, so thirty explosions at once never clip and crackle. Its gain drops at once to fit a peak, then comes back over `release` seconds. The function `audio.newEffect('limiter')` makes one. The engine also puts one with the defaults on the `master` bus of every app, unless the key `audio.limiter` of `haylen.json` is `false`, and `audio.busEffects('master')[1]` returns it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `threshold` | number | `-1` | The highest level of a sample in decibels, from `-60` to `0`, where `0` is full scale. |
| `release` | number | `0.1` | The seconds in which the gain recovers after a peak, from `0` to `10`. |
| `reduction` | number | `0` | The decibels the gain took away at the end of the last block, for meters. Read-only. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`, since a limiter keeps nothing sounding. Read-only. |

A threshold out of range raises `A limiter threshold must be from -60 to 0 decibels.`. A release out of range raises `A limiter release must be from 0 to 10 seconds.`.

```lua
local audio = require('haylen.audio')

local master = audio.busEffects('master')[1]
master.threshold = -2
local sfxLimiter = audio.newEffect('limiter', {threshold = -3, release = 0.05})
audio.addBusEffect('sfx', sfxLimiter)
print(sfxLimiter.reduction, sfxLimiter.attached, sfxLimiter.tail)
```

## Compressor

A `Compressor`, named `haylen.Compressor`, turns down the sound above its `threshold`, so loud and quiet parts sit closer together, such as voices over music or a mix that should feel dense. Above the threshold the level grows by 1 decibel for every `ratio` decibels of the input. The `knee` bends into that slope smoothly. The gain falls over `attack` seconds and comes back over `release` seconds, and `makeup` lifts the result. The loudest channel of each frame sets the gain of every channel, so the stereo image stays where it is. The function `audio.newEffect('compressor')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `threshold` | number | `-24` | The level in decibels where the compression starts, from `-60` to `0`. |
| `ratio` | number | `4` | How many decibels of input make 1 decibel of output above the threshold, from `1` to `20`. |
| `knee` | number | `6` | The width in decibels of the bend around the threshold, from `0` to `24`. |
| `attack` | number | `0.01` | The seconds in which the gain falls, from `0` to `1`. |
| `release` | number | `0.15` | The seconds in which the gain comes back, from `0` to `5`. |
| `makeup` | number | `0` | The decibels added after the compression, from `0` to `24`. |
| `reduction` | number | `0` | The decibels the gain took away at the end of the last block, for meters. Read-only. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`. Read-only. |

A value out of range raises a sentence that names the property and its range, such as `A compressor ratio must be from 1 to 20.`.

```lua
local audio = require('haylen.audio')

local glue = audio.newEffect('compressor', {threshold = -18, ratio = 3, attack = 0.005, release = 0.2, makeup = 4})
audio.addBusEffect('music', glue)
print(glue.reduction)
```

## Distortion

A `Distortion`, named `haylen.Distortion`, bends the wave so its loud parts flatten, which adds the harmonics of an overdriven amplifier, such as a guitar, a broken radio or an engine under strain. The `drive` lifts the input into the curve. The `shape` `'soft'` rounds the peaks and `'hard'` cuts them flat at full scale, so the result never passes full scale. The result mixes at the `wet` level over the input at the `dry` level. The function `audio.newEffect('distortion')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'soft'` | `'soft'` or `'hard'`. |
| `drive` | number | `12` | The decibels that lift the input into the curve, from `0` to `48`. |
| `wet` | number | `1` | The level of the bent sound, `0` or more. |
| `dry` | number | `0` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`. Read-only. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local riff = assets.load('music/riff.ogg')
local fuzz = audio.newEffect('distortion', {shape = 'hard', drive = 24, wet = 0.6, dry = 0.4})
audio.play(riff, {effects = {fuzz}})
```

## Chorus

A `Chorus`, named `haylen.Chorus`, thickens the sound with three copies of it that drift in time, as several players of one part do. Each copy reads the input `delay` seconds late, and a slow wave at `rate` hertz moves that time by up to `depth` seconds. Each channel hears the copies at other places of the wave, which widens the sound. The copies mix at the `wet` level over the input at the `dry` level. The function `audio.newEffect('chorus')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rate` | number | `0.8` | The speed of the slow wave in hertz, from `0.01` to `10`. |
| `depth` | number | `0.003` | The seconds the wave moves each copy by, from `0` to `0.01`. |
| `delay` | number | `0.02` | The seconds each copy arrives after the input, from `0.005` to `0.05`. |
| `wet` | number | `0.5` | The level of the copies together, `0` or more. |
| `dry` | number | `1` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `delay + depth` | The seconds the copies keep sounding after the input ends. Read-only. |

```lua
local audio = require('haylen.audio')

audio.addBusEffect('music', audio.newEffect('chorus', {rate = 0.6, depth = 0.004, wet = 0.4}))
```

## Flanger

A `Flanger`, named `haylen.Flanger`, sweeps a comb of notches up and down the spectrum with one copy of the sound a few milliseconds late, the whoosh of a jet or of a tape slowed by a thumb. The copy reads the input `delay` seconds late, a slow wave at `rate` hertz moves that time by up to `depth` seconds, and `feedback` sends the copy through again, which sharpens the notches, with a negative value that inverts it. The copy mixes at the `wet` level over the input at the `dry` level. The function `audio.newEffect('flanger')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rate` | number | `0.25` | The speed of the slow wave in hertz, from `0.01` to `10`. |
| `depth` | number | `0.002` | The seconds the wave moves the copy by, from `0` to `0.005`. |
| `delay` | number | `0.002` | The seconds the copy arrives after the input, from `0.0005` to `0.01`. |
| `feedback` | number | `0.5` | The share of the copy that goes through again, from `-0.95` to `0.95`. |
| `wet` | number | `0.7` | The level of the copy, `0` or more. |
| `dry` | number | `0.7` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | | The seconds until the passes of the feedback fall 60 decibels. Read-only. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local engine = assets.load('sfx/engine-loop.ogg')
local jet = audio.newEffect('flanger', {rate = 0.1, feedback = 0.8})
audio.play(engine, {loop = true, effects = {jet}})
```

## Gain

A `Gain`, named `haylen.Gain`, sets the `volume` and the `pan` of what passes through it at one place of a chain, such as before a distortion that should be driven harder or after a reverb that should sit to the side. The pan keeps the level of the middle at equal power and moves only the first two channels. A change glides across one block of the mixer, so it never clicks. The function `audio.newEffect('gain')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `volume` | number | `1` | The level, from `0` to `16`, where `1` keeps the input. |
| `pan` | number | `0` | From `-1` for the left to `1` for the right. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`. Read-only. |

```lua
local audio = require('haylen.audio')
local tween = require('haylen.tween')

local side = audio.newEffect('gain', {pan = -0.5})
audio.addBusEffect('ambience', side)
tween.to(side, 4, {pan = 0.5}, {repeatCount = -1, loopMode = 'pingPong'})
```

## PitchShift

A `PitchShift`, named `haylen.PitchShift`, raises or lowers the pitch by `semitones` and keeps the length of the sound, such as a monster voice, a chipmunk voice or a whole bus that slows with the game. Two read heads cross a `window` of the input at the speed of the new pitch and fade into each other, so a longer window smooths low sounds and a shorter one keeps drums tight. The shifted sound mixes at the `wet` level over the input at the `dry` level. The function `audio.newEffect('pitchShift')` makes one. A voice whose pitch should change with its speed takes `voice.pitch` instead.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `semitones` | number | `0` | The semitones the pitch moves by, from `-24` to `24`, where `12` is an octave up. |
| `window` | number | `0.05` | The seconds of input the heads cross, from `0.01` to `0.2`. |
| `wet` | number | `1` | The level of the shifted sound, `0` or more. |
| `dry` | number | `0` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `window` | The seconds the heads keep sounding after the input ends. Read-only. |

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local roar = assets.load('sfx/roar.wav')
local giant = audio.newEffect('pitchShift', {semitones = -7})
audio.play(roar, {effects = {giant}})
```

## Bitcrusher

A `Bitcrusher`, named `haylen.Bitcrusher`, makes the sound coarse as early digital hardware did. The `bits` set how many levels each sample keeps, and the `downsample` factor holds each sample for that many frames of the mixer, which folds high tones down into harsh ones. Both take fractions, so a tween moves them smoothly. The crushed sound mixes at the `wet` level over the input at the `dry` level. The function `audio.newEffect('bitcrusher')` makes one.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bits` | number | `8` | The bits each sample keeps, from `1` to `24`. |
| `downsample` | number | `4` | The frames each sample is held for, from `1` to `64`. |
| `wet` | number | `1` | The level of the crushed sound, `0` or more. |
| `dry` | number | `0` | The level of the input, `0` or more. |
| `attached` | boolean | `false` | Whether it processes a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`. Read-only. |

```lua
local audio = require('haylen.audio')

audio.addBusEffect('music', audio.newEffect('bitcrusher', {bits = 6, downsample = 3}))
```

## Analyzer

An `Analyzer`, named `haylen.Analyzer`, measures the sound of the bus or the voice it joins, for visualizations and effects that react to the sound, and lets the sound through as it is. On the `master` bus it measures what the output plays. The function `audio.newEffect('analyzer')` makes one, and `audio.addBusEffect` or `voice:addEffect` attaches it like any effect, so it hears the sound after the effects added before it. The mixer mixes every channel down to one, keeps the last `size` samples and computes their spectrum every quarter of them, through a Blackman window, a fast Fourier transform and the smoothing. The app reads the newest spectrum and samples at any time without waiting for the mixer, and a read allocates nothing.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | integer | `2048` | The samples of each spectrum, a power of two from `32` to `32768`. The option sets it, and the property is read-only. |
| `bins` | integer | `1024` | The frequency bins of a spectrum, half of `size`. Read-only. |
| `sampleRate` | integer | `0` | The sample rate of the mix in hertz, or `0` before the analyzer joins a bus or a voice. Read-only. |
| `binWidth` | number | `0` | The hertz of each bin, so the bin at position `i` of a buffer holds the frequencies around `(i - 1) * binWidth`. Read-only. |
| `smoothing` | number | `0.8` | The share of the earlier spectrum that each new one keeps, from `0` to `1`. |
| `minDecibels` | number | `-100` | The decibels that read as level `0`, below `maxDecibels`. |
| `maxDecibels` | number | `-30` | The decibels that read as level `1`, above `minDecibels`. |
| `attached` | boolean | `false` | Whether it measures a bus or a voice now. Read-only. |
| `tail` | number | `0` | Always `0`, since an analyzer keeps nothing sounding. Read-only. |

The magnitude of each bin is divided by `size`, so a tone at full scale measures about `-13.5` decibels through the window. A size out of range raises `The size of an audio analyzer must be a power of two from 32 to 32768.`. A smoothing out of range raises `The smoothing of an audio analyzer must be from 0 to 1.`. A minimum that is not below the maximum raises `The minimum decibels of an audio analyzer must be below its maximum decibels, and both must be finite.`.

### analyzer:frequencies(buffer)

Writes the level of each frequency bin of the newest spectrum into a float buffer of [`haylen.collections`](collections.md), from the lowest frequency at its first value, as many as fit, and returns how many it wrote. A level runs from `0` at `minDecibels` to `1` at `maxDecibels`, and silence reads `0`.

### analyzer:waveform(buffer)

Writes the newest samples of the sound into a float buffer of [`haylen.collections`](collections.md), mixed down to one channel and the oldest first, as many as fit, and returns how many it wrote. A buffer shorter than `size` takes the newest samples.

```lua
local audio = require('haylen.audio')
local collections = require('haylen.collections')

local analyzer = audio.newEffect('analyzer', {size = 1024, smoothing = 0.7})
audio.addBusEffect('music', analyzer)
local levels = collections.newFloatBuffer(analyzer.bins)
local samples = collections.newFloatBuffer(analyzer.size)

-- Each frame reads the newest spectrum and samples, such as for the bars of the lowest 32 bins.
analyzer:frequencies(levels)
analyzer:waveform(samples)
for index = 1, 32 do
    print(string.format('%.0f Hz %.2f', (index - 1) * analyzer.binWidth, levels[index]))
end
```

## HrtfSet

An `HrtfSet`, named `haylen.HrtfSet`, holds the impulse responses of the ears of a head, which [`audio.newHrtfSet`](#audionewhrtfsetoptions) makes or an asset of the type `hrtfSet` loads, and [`audio.setHrtfSet`](#audiosethrtfsetset) gives the binaural voices. Two sets of the same responses compare equal with `==`, so the set that `audio.hrtfSet` returns equals the set that the app gave.

| Property | Type | Meaning |
| --- | --- | --- |
| `sampleRate` | integer | The sample rate of the responses in hertz. Read-only. |
| `length` | integer | The samples of the response of each ear. Read-only. |
| `responseCount` | integer | The directions that the set holds. Read-only. |

```lua
local audio = require('haylen.audio')

local head = audio.newHrtfSet({responses = {{left = {1, 0.5}, right = {0.5, 1}}}})
print(head.sampleRate, head.length, head.responseCount) -- 48000 2 1
```

## Events

The engine publishes these events on [`haylen.events`](events.md). Their listeners receive no arguments, besides the tables of `audioSessionChanged`, `audioBuffering` and `audioPlaybackFailed`.

| Event | When |
| --- | --- |
| `audioInterrupted` | The system took the audio, for a phone call, an alarm, Siri or another Android app with the audio focus. Every voice that plays pauses, and `audio.interrupted()` returns `true`. |
| `audioResumed` | The interruption ended while the app is active or plays in the background, or the app became active after it ended. The voices that it paused resume. The audio session is active again unless the system still refuses it, which `audio.outputAvailable()` tells. |
| `audioRouteChanged` | The output moved to another device, such as headphones that were unplugged. |
| `audioUnlocked` | A browser let the output play after the first tap, click or key on the page. |
| `audioBuffering` | A voice of a [remote sound](../audio/audio.md#remote-sounds) waits for the network with `buffering` set to `true`, or plays again with `false`. Its table holds `voice`, the [`Voice`](#voice), and `buffering`. A voice that ends while it waits tells `false` as it ends. |
| `audioPlaybackFailed` | The file of a streamed voice could not be read to its end, such as one whose server went away, so the voice ended early. Its table holds `voice`, the [`Voice`](#voice), and `message`, the reason. |
| `audioSessionChanged` | The combined audio session changed. Its table holds `active`, `category`, `record`, `voice`, `mixWithOthers` and `yield`, as `audio.session()` returns them. |

```lua
local events = require('haylen.events')
local haylen = require('haylen')

events.on('audioInterrupted', function()
    haylen.setPaused(true)
end)

events.on('audioRouteChanged', function()
    print('The output device changed.')
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | An options table has a key that the function does not take. |
| `The app has no audio input. Add a plugin of the microphone, which provides it with its permission.` | The function `audio.openInput` ran in an app whose plugins bring no microphone. |
| `An audio input holds more than 0 and at most 60 seconds of samples between two reads.` | The function `audio.openInput` got `seconds` outside that range. |
| `A request of the audio session mixes with other apps only in the category "playback", since "ambient" always mixes and "soloAmbient" never does.` | The function `audio.addSessionRequest` got `mixWithOthers` with another category. |
| `Audio data is not a file of a sound format that the engine or a plugin decodes, which are <extensions>.` | The function `audio.newSound` or a `sound` asset got bytes that are not a sound file. |
| `Audio data contains no samples.` | The function `audio.newSound` got a file or raw samples without a sample. |
| `The sound "<name>" holds a sample that is not a finite number, which would silence the bus that plays it. Make the sound again without such samples.` | A `sound` asset, `audio.newSound` or `audio.openSoundAsync` got a sound of floats with such a sample. A decoded sound does not load, and the voice of a streamed one ends where it reaches the sample. A sound without a name starts the sentence with `The sound holds`. |
| `The samples of an audio stream must be finite numbers, so the stream takes none of these.` | The method `stream:push` got a sample that is not a finite number. |
| `The sound declares <count> channels, while a sound takes from 1 to 254. Convert the sound to fewer channels, such as 2.` | The function `audio.newSound` or a `sound` asset got a file that decodes whole and declares more channels. |
| `A waveform takes from 1 to 65536 columns.` | The method `sound:waveformAsync` got a count of columns outside that range. |
| `The sound declares a sample rate of <rate> with <count> channels, while a streamed sound takes a sample rate from 1 to 384000 and from 1 to 254 channels. Convert the sound to a format in that range, such as 48000 with 2 channels.` | The function `audio.newSound` or an asset with `stream = true` got a file whose header declares such a format. |
| `The option "format" of "newSound" is invalid: unknown value '<format>'.` | The option `format` of `audio.newSound` names another format. |
| `Raw audio needs a sample rate and channels.` | The function `audio.newSound` got raw samples without `sampleRate` or `channels`. |
| `Samples of this format take <n> bytes each, which <m> bytes do not fill.` | The bytes of raw samples do not fill whole samples. |
| `Raw audio samples come in whole frames, one sample for every channel.` | The raw samples do not fill whole frames. |
| `Only raw samples take a sample rate and channels, together with their format.` | The function `audio.newSound` got `sampleRate` or `channels` for a file. |
| `Raw samples are decoded already, so they cannot stream.` | The function `audio.newSound` got raw samples with `stream = true`. |
| `The Ogg Vorbis file holds a packet larger than 1 MiB, the most that a streamed sound reads at once.` | A voice of a streamed Ogg Vorbis sound reached such a packet. The voice ends, and the engine reports the error. |
| `The Ogg file holds a packet larger than 1 MiB, the most that a sound reads at once.` | An Ogg Opus sound reached such a packet. A voice of a streamed sound ends, and the engine reports the error. |
| `The Ogg file is damaged. Export the sound again, or copy the file again from where it came.` | An Ogg Opus sound reached a page whose bytes do not match its checksum. A voice of a streamed sound ends, and the engine reports the error. |
| `The Ogg Opus file is damaged. Export the sound again, or copy the file again from where it came.` | An Ogg Opus sound reached a packet that does not decode. A voice of a streamed sound ends, and the engine reports the error. |
| `The Ogg Opus file ends before its sound. Export the sound again, or copy the file again from where it came.` | An Ogg Opus file holds only a part of its headers. |
| `The audio data does not decode as an Ogg Opus file.` | An Ogg Opus file has a header that is not valid. |
| `The Ogg Opus file holds a sound field, which has no speakers. Export the sound in stereo or in a layout of speakers up to 7.1.` | An Ogg Opus file holds ambisonic sound. |
| `The audio bus "<name>" does not exist. Add it with "audio.addBus" first.` | A call names a bus that does not exist. |
| `An audio bus needs a non-empty name that no other bus uses, not "<name>".` | The function `audio.addBus` got an empty name or the name of another bus. |
| `Every mixer keeps the audio bus "<name>". Remove only a bus that the app added.` | The function `audio.removeBus` got a bus that every mixer starts with. |
| `The priority of a voice runs from 0 to 255.` | The function `audio.play` got a `priority` out of range. |
| `A pitch variation must be at least 0 and smaller than the pitch.` | The function `audio.play` got a bad `pitchVariation`. |
| `Audio needs a finite volume.` | The function `audio.play` or the property `volume` of a voice got a volume that is not finite, such as `0 / 0` or `math.huge`. |
| `Audio needs a finite pitch above 0.` | The function `audio.play` or the property `pitch` of a voice got a pitch of `0` or less, or one that is not finite. |
| `Audio needs a finite pan.` | The function `audio.play` or the property `pan` of a voice got a pan that is not finite. |
| `Audio needs a low-frequency send from 0 to 1.` | The function `audio.play` or the property `lowFrequencySend` of a voice got a share outside `0` to `1`. |
| `Audio needs a finite start time.` | The function `audio.play` or `audio.playMusic` got a `startAt` that is not finite. |
| `Audio needs a finite position.` | The function `audio.play` or the property `position` or `emitter` of a voice got a coordinate that is not finite. |
| `Audio needs a finite velocity.` | The function `audio.play` or the property `emitter` of a voice got a velocity that is not finite. |
| `A voice takes "x" and "y" on the plane of a 2D scene or "position", not both.` | The function `audio.play` got `x` or `y` together with `position`. |
| `The options "velocity", "direction", "cone" and "falloff" need the place of the voice in "x" and "y" or in "position".` | The function `audio.play` got a `velocity`, `direction`, `cone` or `falloff` without a place. |
| `The direction of an audio emitter must be finite and not zero.` | The function `audio.play` or the property `emitter` of a voice got a `direction` that is not finite or has no length. |
| `The cone of an audio emitter needs angles of 0 <= inner <= outer <= a full turn in radians and outer gains from 0 to 1.` | The function `audio.play` or the property `emitter` of a voice got a bad `cone`. |
| `Audio needs a finite time.` | The property `time` of a voice got a time that is not finite. |
| `Audio needs a finite bus volume.` | The function `audio.setBusVolume` got a volume that is not finite. |
| `Audio needs a fade from 0 to 86400 seconds.` | A fade is below `0`, longer than a day or not a number: the `fadeIn` of `audio.play`, the `fade` of `audio.playMusic`, the `fadeOut` of `voice:stop`, or the fade of `audio.stopAll`, `audio.stopMusic` or `audio.setBusVolume`. |
| `A loop needs 0 <= loopStart < loopEnd <= the length of the sound.` | The function `audio.play` or `audio.playMusic` got loop points outside the sound or in the wrong order. |
| `A loop needs to span at least one frame of the sound.` | The loop points lie closer than one frame of the sound. |
| `A tap of the audio holds more than 0 and at most 60 seconds of mix between two reads.` | The function `audio.openTap` got `seconds` out of range. |
| `The audio has as many taps open as it holds. Close a tap before opening another one.` | The function `audio.openTap` was called while 8 taps are open. |
| `The voice of a live sound cannot move to another time, since its source plays only forward.` | The property `time` of a voice of a live source of `audio.openSoundAsync` was set. |
| `A live sound plays from where its source is, so its voice takes no start time and no loop region.` | The function `audio.play` or `audio.playMusic` got `startAt` or loop points for a live source. |
| `The "cacheSize" of a remote sound must be a whole number of bytes.` | The function `audio.openSoundAsync` got a `cacheSize` that is not a whole number above `0`. |
| `The "readAhead" of a remote sound must be a finite number of seconds above 0.` | The function `audio.openSoundAsync` got a `readAhead` of `0` or less, or one that is not finite. |
| `The "timeout" of a remote sound must be a number of seconds above 0 and up to a day.` | The function `audio.openSoundAsync` got a `timeout` out of range. |
| `The cache of a file of the network must hold twice its read-ahead of <n> bytes and a block more, so it needs at least <m> bytes.` | The function `audio.openSoundAsync` got a `cacheSize` too small for the smallest read-ahead. |
| `The read-ahead of <s> seconds of "<address>" takes <n> bytes, more than half of its cache of <c> bytes. Raise "cacheSize" or lower "readAhead".` | The promise of `audio.openSoundAsync` rejects with it once the bitrate of the file is known. |
| `The address "<address>" is no "http" or "https" address.` | The function `audio.openSoundAsync` got another address. The call raises it. |
| `The voice of a live audio stream cannot move to another time.` | The property `time` of the voice of an audio stream was set. |
| `The "steal" of a sound limit must be "oldest", "quietest" or "none".` | The function `audio.setLimit` got another `steal`. |
| `The cooldown of a sound must be a finite number of seconds from 0.` | The function `audio.setLimit` got a negative cooldown, or one that is not finite. |
| `Audio needs a finite spatialization setting.` | The function `audio.setSpatialization` got a value that is not finite. |
| `Audio attenuation needs 0 <= minimum distance < maximum distance.` | The function `audio.setSpatialization` got bad distances. |
| `The inverse and exponential audio models need a minimum distance above 0.` | The function `audio.setSpatialization` picked one of these models with a `minDistance` of `0`. |
| `The audio bus "<bus>" of a "sound3d" component does not exist. Add the bus first or name another one.` | A [`sound3d`](#the-sound3d-component) component named a bus that the mixer does not have. |
| `The audio rolloff, Doppler factor and air absorption cannot be negative.` | The function `audio.setSpatialization` got a negative `rolloff`, `doppler` or `airAbsorption`. |
| `The rolloff of an audio emitter cannot be negative.` | The `falloff` of a voice got a negative `rolloff`. |
| `The audio pan distance and speed of sound must be positive.` | The function `audio.setSpatialization` got a `panDistance` or `speedOfSound` of `0` or less. |
| `The audio effect must be "lowpass", "highpass", "bandpass", "notch", "allpass", "peak", "lowShelf", "highShelf", "delay", "reverb", "earlyReflections", "limiter", "analyzer", "compressor", "distortion", "chorus", "flanger", "gain", "pitchShift" or "bitcrusher", not "<kind>".` | The function `audio.newEffect` got an unknown kind. |
| `The audio effect already processes another bus or voice.` | An effect was added while it is still on a bus or a voice, or still rings out after its voice ended. |
| `The option "effects" must be a list of audio effects and descriptions of them.` | The option `effects` of `audio.play` is not a list of effects. |
| `A filter cutoff must be a positive frequency.` | A filter got a cutoff of `0` or less. |
| `A filter "q" must be positive.` | A filter got a `q` of `0` or less. |
| `A filter gain must be between -96 and 96 decibels.` | A peak or shelf filter got a gain out of range, or one that is not a number. |
| `Only peak and shelf filters have a gain.` | Another filter got a gain. |
| `A delay time must be between 0 and the largest time of the delay.` | A delay got a `time` out of range. |
| `A delay feedback must be at least 0 and below 1.` | A delay got a `feedback` out of range. |
| `A delay wet level must be 0 or more.` | A delay got a negative `wet`. |
| `A delay dry level must be 0 or more.` | A delay got a negative `dry`. |
| `A delay needs a largest time above 0 and up to 10 seconds.` | The function `audio.newEffect` got a bad `maxTime`. |
| `A reverb <parameter> must be between 0 and 1.` | A reverb got a parameter out of range. |
| `A limiter threshold must be from -60 to 0 decibels.` | A limiter got a threshold out of range. |
| `A limiter release must be from 0 to 10 seconds.` | A limiter got a release out of range. |
| `The size of an audio analyzer must be a power of two from 32 to 32768.` | An analyzer got a size that is not a power of two in its range. |
| `The smoothing of an audio analyzer must be from 0 to 1.` | An analyzer got a smoothing out of range. |
| `The minimum decibels of an audio analyzer must be below its maximum decibels, and both must be finite.` | An analyzer got a range of decibels that is empty or not finite. |
| `The option "responses" of "audio.newHrtfSet" needs the list of the responses of the head.` | The function `audio.newHrtfSet` got no `responses`. |
| `Each response of "audio.newHrtfSet" needs the samples of both ears in "left" and "right".` | A response of `audio.newHrtfSet` lacks `left` or `right`. |
| `The samples of the left ear are a list of numbers, and entry <n> is not a number.` | A response of `audio.newHrtfSet` holds a value that is not a number, and the same for the right ear. |
| `The responses of a head need a sample rate from 8000 to 384000 hertz, not <rate>.` | The function `audio.newHrtfSet` got a `sampleRate` out of range. |
| `The responses of a head need from 1 to 16384 directions, not <count>.` | The function `audio.newHrtfSet` got no response or too many. |
| `The response of each ear needs from 1 to 2048 samples, not <count>.` | The responses of `audio.newHrtfSet` are empty or too long. |
| `The responses of both ears of every direction need the same count of samples, <count>.` | The responses of `audio.newHrtfSet` differ in length. |
| `The direction of a response of a head needs a finite azimuth and elevation.` | A response of `audio.newHrtfSet` has a direction that is not finite. |
| `A response of a head holds a sample that is not a finite number.` | A response of `audio.newHrtfSet` holds a sample that is not finite. |
| `A response of a head is silent in both ears.` | A response of `audio.newHrtfSet` holds only zeros. |
| `The responses of a head must have the sample rate of the audio, <rate> hertz, not <other>.` | The function `audio.setHrtfSet` got a set at another sample rate than the audio. |
| `audio effect expected` | A function that takes an effect got another value. It comes inside a bad argument error. |
| `expected a non-negative integer` | The seed of `audio.seedVariation` is negative. It comes inside a bad argument error. |
| `The type "haylen.Sound" has no member "<name>".` | The code read a member that a sound does not have. |
| `An audio stream plays from 8000 to 192000 samples a second, and <rate> is outside that range.` | The `sampleRate` of `audio.newStream` is out of range. |
| `An audio stream has from 1 to 8 channels, and <count> is outside that range.` | The `channels` of `audio.newStream` are out of range. |
| `An audio stream keeps room for at least 1 frame and at most <most> frames of <channels> channels, and a capacity of <capacity> is outside that range.` | The `capacity` of `audio.newStream` is out of range. |
