# 📻 A sound with a place in 3D

A radio flies in a circle before the camera, and its sound comes from where it is: from the left, from the right, and louder when it is near.

```lua
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Room = {}

-- Makes a beep that repeats. A file loads with `assets.load('audio/radio.ogg')`.
function Room:makeBeep()
    local rate, samples = 22050, {}
    for index = 1, rate // 2 do
        local time = index / rate
        samples[index] = string.pack('<f', math.sin(time * 440 * 2 * math.pi) * math.exp(-time * 10) * 0.5)
    end
    return audio.newSound(table.concat(samples), {format = 'float32', sampleRate = rate, channels = 1})
end

function Room:load()
    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    local floor = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(30, 30)}))
    self.view:add({mesh = floor, materials = {graphics3d.newMaterial({baseColor = '#C9B28A', roughness = 0.9})}})
    local radio = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(0.8, 0.5, 0.3)}))
    self.radio = self.view:add({mesh = radio, materials = {graphics3d.newMaterial({baseColor = '#D8432F'})}})

    self.camera = graphics3d.newCamera({position = m.vec3(0, 1.7, 5), target = m.vec3(0, 1, 0), clear = 'environment'})
    self.voice = audio.play(self:makeBeep(), {loop = true, position = m.vec3(0, 1, 0)})
end

function Room:update(dt)
    local angle = haylen.elapsed() * 0.8
    local place = m.vec3(math.sin(angle) * 3, 1, math.cos(angle) * 3)
    self.radio.transform = m.compose(place, m.fromAxisAngle(m.up(), angle))

    -- The voice moves with the radio, and the camera is the ear.
    self.voice.position = place
    audio.setListener(self.camera:audioListener())
end

function Room:unload()
    self.voice:stop()
end

function Room:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Room)
```

- In 2D a voice takes `x` and `y` in place of `position`, and `camera:audioListener()` of a 2D camera is the ear.
- A 3D node plays a sound file by itself with the component `sound3d`, and `listener3d` makes a node the ear.

Read more in the [spatial audio guide](../audio/spatial.md) and the [reference of `haylen.audio`](../lua-api/audio.md#positional-audio).
