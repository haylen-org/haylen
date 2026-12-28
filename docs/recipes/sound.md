# 🔊 Sounds, music and a volume

Space plays a bell, the melody repeats as music, and the up and down arrows change the volume. The app makes its sounds in code, so it needs no file.

```lua
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'ring', type = 'button', bindings = {'key:space', 'mouse:left', 'button:south'}},
    {name = 'louder', type = 'button', bindings = {'key:up', 'button:dpadUp'}},
    {name = 'quieter', type = 'button', bindings = {'key:down', 'button:dpadDown'}},
}})

local Player = {volume = 0.6}

-- Plays the notes, in hertz, one after another. A file loads with `assets.load('audio/bell.ogg')`.
function Player:makeSound(notes, seconds)
    local rate, samples = 22050, {}
    for _, note in ipairs(notes) do
        for index = 1, math.floor(rate * seconds) do
            local time = index / rate
            samples[#samples + 1] = string.pack('<f', math.sin(time * note * 2 * math.pi) * math.exp(-time * 5) * 0.4)
        end
    end
    return audio.newSound(table.concat(samples), {format = 'float32', sampleRate = rate, channels = 1})
end

function Player:enter()
    self.bell = self:makeSound({880}, 1)
    self.melody = self:makeSound({262, 330, 392, 523, 392, 330}, 0.4)
    audio.setBusVolume('music', self.volume)
    audio.playMusic(self.melody, {volume = 0.5, fade = 2})
end

function Player:update(dt)
    if input.pressed('ring') then
        audio.play(self.bell, {pitchVariation = 0.1})
    end

    local change = (input.pressed('louder') and 0.1 or 0) - (input.pressed('quieter') and 0.1 or 0)
    if change ~= 0 then
        self.volume = math.max(0, math.min(1, self.volume + change))
        audio.setBusVolume('music', self.volume)
    end
end

function Player:exit()
    audio.stopMusic()
end

function Player:render()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, string.format('Music %.0f%%', self.volume * 100), 960, 540, {size = 72, anchor = {0.5, 0.5}})
end

scene.push(Player)
```

- A sound plays on the bus `'sfx'` and music on the bus `'music'`, so each one has its own volume.
- Load long music as a stream, with `assets.load('audio/day.mp3', 'sound', {stream = true})`.
- A browser stays silent until the first press of a key, a button or a finger.

Read more in the [audio guide](../audio/audio.md) and the [reference of `haylen.audio`](../lua-api/audio.md).
