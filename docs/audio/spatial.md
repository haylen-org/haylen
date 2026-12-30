# 🎧 Spatial audio

This guide explains sounds that come from a place: the listener that hears them, voices in the plane of a 2D scene and in the world of a 3D scene, how their volume falls with the distance, the pan, the Doppler effect and binaural sound for headphones, and the acoustics of places, with walls that muffle a voice, the reverberation of rooms and early reflections. The [audio guide](audio.md) covers sounds, voices, buses, music and effects, and its section on [speakers and channel layouts](audio.md#speakers-and-channel-layouts) tells which speakers a voice in the world plays from. The [`haylen.audio` reference](../lua-api/audio.md) lists every function, option and error.

## Positional audio

A voice becomes positional when `audio.play` receives a place, or when the `position` or the `emitter` of the voice gives it one. The place of a voice, its emitter, lives in one of two spaces. The plane is the plane of a 2D scene, in the units of its world, where `x` and `y` place a voice. The world is the world of a 3D scene, in meters, where `position` places a voice. Each space keeps its own settings, so a 2D scene and a 3D scene that play at once each sound right. The listener is the point in the world that hears. It has a `position`, a `forward` and an `up` that give its right, along which voices pan, and a `velocity` that the Doppler effect reads, and it stays at the origin, facing `-z` with `+y` up, until `audio.setListener(listener)` places it. A 2D world keeps it at `z` 0 with those directions, so its right is `+x`. The engine updates every positional voice once per frame, after the scenes update. So it is enough to place the listener and move the voices in `update`. A listener that moves places every positional voice for its new place at once, so a listener that follows the head in [XR](../xr/xr.md#the-frame) hears from the pose that the runtime predicts for the frame.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local chop = assets.load('audio/effects/chop.ogg')
audio.setSpatialization({space = 'plane', maxDistance = 1200, panDistance = 800, doppler = 1})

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

A glTF file of `KHR_audio_emitter` carries sounds of its own, which the copies of the [model](../3d/models.md#sounds-of-gltf) play from the nodes of the file.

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
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true, position = {0, 1, -3}})
radio.emitter = {position = {0, 1, -3}, direction = {0, 0, 1}, cone = {innerAngle = math.rad(60), outerAngle = math.rad(200), outerGain = 0.25, outerHighGain = 0.3}}
```

In a [large world](../3d/world-cells.md#worlds-of-many-kilometers) the origin moves, and the sound moves with the tree whose `listener3d` component places the listener, so a voice at a point stays there and no Doppler effect is heard. An app that places the listener itself calls `audio.shiftOrigin(event.offset)` as the event `originShifted` tells it.

### How the volume falls

The function [`audio.setSpatialization(settings)`](../lua-api/audio.md#audiosetspatializationsettings) picks the fade model and its distances for the space that `space` names, `'plane'` or `'world'`. Every model measures the distance `d` clamped between `minDistance` and `maxDistance`. A voice within `minDistance` plays at full volume.

| Model | Volume at distance `d` |
| --- | --- |
| `'linear'` | `1 - rolloff * (d - minDistance) / (maxDistance - minDistance)`. With a rolloff of `1`, it reaches silence at `maxDistance`. |
| `'inverse'` | `minDistance / (minDistance + rolloff * (d - minDistance))`. This is the natural fade of sound, which never reaches silence. |
| `'exponential'` | `(d / minDistance) ^ -rolloff`. |

The models `'inverse'` and `'exponential'` need a `minDistance` above `0`. They keep the volume they reach at `maxDistance` for every voice farther away. The `'linear'` model, the default of the plane, suits most 2D games, because a sound off the screen should fall silent. The `'inverse'` model, the default of the world, from 1 meter to 500 meters, is how sound fades in air. The function `audio.distanceGain(distance, space)` returns the volume of a distance, such as for a chart of the fade.

One voice can fade in its own way through a `falloff`, such as a small bell that only a listener nearby hears beside a siren that carries over the whole city. It holds a `model`, a `minDistance`, a `maxDistance` and a `rolloff`, and what it leaves out comes from the settings of the space. The other voices of the space keep the settings of the space.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.play(assets.load('sfx/bell.ogg'), {position = {4, 1, 0}, falloff = {model = 'linear', minDistance = 1, maxDistance = 12}})
```

The air also takes the highs of a far voice, so a distant thunder sounds dull. The setting `airAbsorption` gives the decibels of the highs above 5000 hertz that a voice loses in every unit of distance past `minDistance`, up to `maxDistance`. The world loses 0.05 decibels in every meter, as air does, and the plane keeps its highs, so a 2D game sounds as it did unless it asks for the air.

```lua
local audio = require('haylen.audio')

audio.setSpatialization({space = 'world', airAbsorption = 0.1})
audio.setSpatialization({space = 'plane', airAbsorption = 0.005})
```

### Seeing the voices

The debug drawing `audio` shows where every positional voice sounds from, over the canvases of a 2D world and the views of 3D. A ring marks `minDistance`, inside which the voice plays at full volume, and a fainter ring marks `maxDistance`, where its fade ends. A voice with a cone shows its inner cone and, fainter, its outer cone. So a voice that nobody hears tells at once whether the listener stands outside its rings or behind its cone. The function `audio.emitters()` returns the same places as a list, such as for a map of the sounds.

```lua
local debugging = require('haylen.debug')

debugging.setDrawing('audio', true)
```

### Pan and the Doppler effect

A voice on the plane pans by its offset along the right of the listener, measured against `panDistance`, and adds its own `pan`. So a voice to the right sounds on the right, and a voice straight above or below the listener of a 2D world stays in the center. A voice in the world pans by its direction from the listener: the pan is the sine of the angle between that direction and the front of the listener, so a voice straight to the right has the pan `1`, a voice in front or behind stays in the center, and a voice closer than `panDistance` moves toward the center as it reaches the head. The pan lowers only the side away from the voice.

On speakers a voice right at one side plays from the speaker of that side alone, since both ears hear every speaker. Headphones reach one ear each, and an ear that hears nothing feels wrong, as no sound around a head does that. So unless the platform names speakers as the output, the ear away from the voice keeps 35 percent of its sound, which is 9 decibels under the near ear. This also holds where the platform does not know what plays, such as a page or a Bluetooth output. The `pan` that the app gives a voice itself stays as it is, so a sound with the pan `-1` and no place still plays on the left alone.

The Doppler effect is the rise in pitch of a sound that comes closer and the fall of one that moves away. It is on when `doppler` is above `0`, which is the default of the world and not of the plane. The engine takes how fast the listener and each voice move toward each other along the line between them: the `velocity` that the app gives the listener, and the `velocity` of each voice, which the engine measures from its movement between frames unless its emitter gives one, so an app only moves the voices. The new pitch is `(speedOfSound + doppler * listenerSpeed) / (speedOfSound - doppler * voiceSpeed)`, where each speed counts toward the other side. It stays within two octaves up or down. The property `pitch` of a voice keeps returning the pitch the app set, without the shift.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')
local scene = require('haylen.scene')

-- A car drives past the listener from left to right and its pitch drops as it passes.
audio.setSpatialization({space = 'plane', doppler = 1, speedOfSound = 3430})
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

Each binaural voice plays through a convolution in blocks of 64 frames, so it reaches the output one block later than a voice that pans. Between the measured directions the engine blends the three nearest responses with their delays, and when a voice moves, the next block fades from the old responses to the new ones while the delay of each ear glides, so a voice that circles the head never clicks. A voice near the head also plays louder in the near ear than in the far one, since each ear has its own distance from it. The difference grows as the voice comes closer, to 6 decibels at a quarter of a meter, and it is small past a meter. At most 16 voices play binaural at once, the loudest first, and the others play as a balance of the ears.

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

Acoustics are what the places of a world do to its sound: a wall between the listener and a voice muffles it, a cave adds its echoes to the steps inside it, and a voice that leaves the cave sounds dry again. The mixer offers four parts for this, which work on every platform and from C++ and Lua alike: the occlusion of a voice, the sends of a voice to other buses, zones that route and send the voices inside them, and the effect of early reflections. A plugin that provides the mixer of the app hears every one of them through the [mixer for plugins](audio.md#the-mixer-for-plugins-of-any-language).

### Occlusion

The occlusion of a positional voice tells the mixer what lies between it and the listener, as two shares from `0` to `1`. The direct share lowers what the listener hears straight from the voice and muffles its highs more than its lows, the way a wall lets the bass of music through, so `1` silences the direct sound. The reverb share lowers what the voice sends to reverb buses, since a voice in another room reaches the reverb of the room of the listener less. A voice without a place takes no occlusion, because it stands nowhere.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local radio = audio.play(assets.load('sfx/radio.ogg'), {loop = true, position = {0, 1, -6}})

-- The door closes between the listener and the radio.
radio.occlusion = {direct = 0.7, reverb = 0.3}
```

An app sets the occlusion itself, such as from the doors it knows, or lets the bodies of a physics world set it, as [occlusion from physics](#occlusion-from-physics) shows.

### Sends

A voice plays on its own bus and can also send a share of itself to other buses, such as a bus whose [effects](audio.md#effects) hold a reverb. The voice reaches each bus once, its own bus at its volume and every send at its level, so the dry sound and the room sound mix like two cables from one mixing desk. The method `voice:setSend(bus, level)` sets a send, and a level of `0` ends it. The property `voice.bus` moves the voice to another bus while it plays.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

audio.addBus('hall')
audio.addBusEffect('hall', audio.newEffect('reverb', {size = 0.8, wet = 1, dry = 0}))

local steps = audio.play(assets.load('sfx/steps.ogg'), {loop = true, position = {0, 0, -2}})
steps:setSend('hall', 0.4)
```

### Zones

A zone is an area of a space, a box or a sphere, that changes the positional voices inside it: it routes them to its bus, sends them to its reverb bus, or both. A cave, a hall or a car is a zone. The send of a zone grows from nothing at its edge to its level at `blend` meters inside, so a voice that walks into the cave takes its echoes in step by step, and where zones overlap the zone of the highest `priority` wins, such as a closet inside a hall. The mixer places the voices in the zones once per frame, together with their positions. A voice that leaves every zone goes back to its own bus and keeps the sends that the app gave it.

```lua
local audio = require('haylen.audio')

audio.addBus('cave')
audio.addBusEffect('cave', audio.newEffect('reverb', {size = 0.9, wet = 1, dry = 0}))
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

### Occlusion from physics

The bodies of a 2D or a 3D world can set the occlusion of the voices themselves. The method `world:addSoundOcclusion` of [`haylen.physics2d`](../lua-api/physics2d.md#soundocclusion2d) and of [`haylen.physics3d`](../lua-api/physics3d.md#soundocclusion3d) makes an occlusion that casts, after every step and in one batch on the workers, five rays from the listener to each voice it follows: one to the voice and four to points around it. The share of the rays that bodies block sets the occlusion of the voice, so a voice half hidden by a pillar sounds half muffled, and the change glides over `smoothing` seconds, so a voice that passes behind a column fades instead of snapping. The occlusion runs in C++, so a hundred voices cost no call of Lua each.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

local garage = {}

function garage:enter()
    local world = physics3d.world(scene.world(self))
    local player = world:addBody({position = {0, 1, 0}, shape = physics3d.newBox({0.6, 1.8, 0.6})})
    local occlusion = world:addSoundOcclusion({direct = 0.9, reverb = 0.5, ignore = {player}})
    local engine = audio.play(assets.load('sfx/engine.ogg'), {loop = true, position = {4, 0, -12}})
    occlusion:addVoice(engine)
end

return garage
```

A 2D world hears the voices of the plane, whose `position` holds `x` and `y`, and its `spread` is in world units:

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local cellar = {}

function cellar:enter()
    local world = physics2d.world(scene.world(self))
    world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newBox({20, 400})})
    local hero = world:addBody({position = {0, 0}, shape = physics2d.newBox({24, 48})})
    audio.setListener({position = m.vec3(0, 0, 0)})

    -- The wall muffles the fire, whose bass still comes through.
    local occlusion = world:addSoundOcclusion({direct = 0.8, reverb = 0.3, spread = 24, ignore = {hero}})
    occlusion:addVoice(audio.play(assets.load('sfx/fire.ogg'), {loop = true, x = 400, y = 0}))
end

return cellar
```
