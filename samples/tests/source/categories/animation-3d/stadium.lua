-- A stadium crowd: thousands of characters whose clips were baked into a texture that the vertex stage reads, so each one plays its own clip at its own time while nothing runs for it on the CPU. The model bakes on a worker when the test opens, the person picks how many characters stand on the plinth, what they play and whether they play in step, each at a time of its own or as a wave that runs through the crowd from the point that a tap picks, and slows the time of the world until the crowd stands still.
local assets = require('haylen.assets')
local animation3d = require('haylen.animation3d')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Buddy = require('categories.animation-3d.buddy')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Stadium = haylen.class('Stadium3D', Stage3D)

Stadium.yaw = math.rad(-18)
Stadium.pitch = math.rad(30)

-- The counts of the stepper, and how many characters stand in each row and how many rows there are for each of them.
Stadium.counts = {{id = '100', text = '100'}, {id = '900', text = '900'}, {id = '4096', text = '4096'}}
Stadium.sides = {['100'] = 10, ['900'] = 30, ['4096'] = 64}
Stadium.clips = {{id = 'wave', text = 'Wave'}, {id = 'idle', text = 'Idle'}, {id = 'walk', text = 'March'}, {id = 'mixed', text = 'Mixed'}}
Stadium.timings = {{id = 'ripple', text = 'A wave from a point'}, {id = 'own', text = 'Each its own'}, {id = 'step', text = 'In step'}}

-- The clips that a mixed crowd plays in turn, and the shirts of the blocks of the crowd, which tint the white of the model.
Stadium.mix = {'wave', 'idle', 'walk', 'wave', 'idle'}
Stadium.shirts = {'#FFFFFFFF', '#FFFFE08A', '#FF9CC8FF', '#FFFFB3A8'}
Stadium.block = 8

-- The room between two characters of a row and between two rows, the height of a raised hand, and how fast the wave runs through the crowd, in meters and meters per second.
Stadium.room = 1.15
Stadium.rowRoom = 1.1
Stadium.height = 2
Stadium.waveSpeed = 8

-- The frames of each second that the clips bake at, which the vertex stage blends between, and the levels of detail of the far characters.
Stadium.framesPerSecond = 15
Stadium.lods = {levels = 3, ratio = 0.35, maxError = 0.05, screenSize = 0.35}

-- The frame of the walk where the test compares the baked vertices with the skin of the CPU, and the farthest that one may lie from it, in meters.
Stadium.checkedFrame = 5
Stadium.tolerance = 0.001

function Stadium:enter()
    self.results = Results(self.entry.code)
    self.count = '900'
    self.clip = 'wave'
    self.timing = 'ripple'
    self.origin = m.vec3(-12, 0, 12)
    self.people = {}
    self.baking = true

    local largest = Stadium.sides['4096']
    self:ground({size = m.vec2(largest * Stadium.room + 3, largest * Stadium.rowRoom + 3), center = m.vec2(0, 0)})
    self:look({bounds = Stadium.boundsOf(Stadium.sides[self.count])})
    self:frame({
        hint = 'Every character plays a clip of its own from one texture of baked frames, at the time that its custom data gives, so the whole crowd draws in a few calls and costs the CPU nothing while it plays. Tap the crowd to start a wave there.',
        act = 'Start a wave there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Characters', ui.stepper{id = 'count', items = Stadium.counts, selected = self.count, loop = true, onChange = function(event) self:setCount(event.selected) end}},
            ui.formField{label = 'Clip', ui.stepper{id = 'clip', items = Stadium.clips, selected = self.clip, loop = true, onChange = function(event) self:setClip(event.selected) end}},
            ui.formField{label = 'Timing', ui.stepper{id = 'timing', items = Stadium.timings, selected = self.timing, loop = true, onChange = function(event) self:setTiming(event.selected) end}},
            ui.formField{label = 'Time of the world', ui.slider{id = 'scale', min = 0, max = 2, step = 0.1, value = 1, showValue = true, decimals = 1, onChange = function(event) self:renderWorld().timeScale = event.value end}},
        },
    })
    self:bake()
end

-- Bakes the clips of the model on a worker and shows the crowd once the frames arrive.
function Stadium:bake()
    haylen.spawn(function()
        local data, failure = graphics3d.bakeVertexAnimationAsync(assets.bytes(Buddy.path), {name = Buddy.path, framesPerSecond = Stadium.framesPerSecond, lods = Stadium.lods, owner = self}):await()
        self.baking = false
        if not data then
            self.results:set('baked', 'fail', 'The clips of the model bake into frames', tostring(failure))
            return
        end
        self.data = data
        self.animation = graphics3d.newVertexAnimation(data, 'buddy crowd')
        self.materials = {self.animation:newMaterial(Buddy.material())}
        self:placePeople()
        self:checkFrames()
    end, {owner = self})
end

-- The box around a square crowd with that many characters in each row, which the camera frames.
function Stadium.boundsOf(side)
    local x, z = side * Stadium.room / 2, side * Stadium.rowRoom / 2
    return m.box3d({-x, 0, -z}, {x, Stadium.height, z})
end

-- A number from 0 to 1 of each character that stays the same, so every run looks alike.
function Stadium.shareOf(index)
    local pattern = math.sin(index * 12.9898) * 43758.5453
    return pattern - math.floor(pattern)
end

-- Fills the plinth with a square of characters that face the front, with the shirts of a block for each 8 of them.
function Stadium:placePeople()
    local world = self:renderWorld()
    for _, person in ipairs(self.people) do
        world:remove(person.instance)
    end
    self.people = {}

    local side = Stadium.sides[self.count]
    for index = 0, side * side - 1 do
        local column, row = index % side, index // side
        local place = m.vec3((column - (side - 1) / 2) * Stadium.room, 0, (row - (side - 1) / 2) * Stadium.rowRoom)
        local shirt = Stadium.shirts[(column // Stadium.block + row // Stadium.block * 2) % #Stadium.shirts + 1]
        local instance = world:add({mesh = self.animation.mesh, materials = self.materials, transform = m.compose(place), tint = shirt, customData = self:playbackOf(index + 1, place)})
        self.people[index + 1] = {instance = instance, place = place}
    end
end

-- The custom data of a character: its clip, its speed and where it starts now. In a wave, each character runs behind the point where the wave starts by the time that the wave takes to reach it.
function Stadium:playbackOf(index, place)
    local clip = self.clip == 'mixed' and Stadium.mix[(index - 1) % #Stadium.mix + 1] or self.clip
    local playback = {clip = clip, worldTime = self:renderWorld().time}
    if self.timing == 'own' then
        playback.speed = 0.85 + Stadium.shareOf(index) * 0.3
        playback.time = Stadium.shareOf(index + 0.5) * 2
    elseif self.timing == 'ripple' then
        playback.time = -place:distance(self.origin) / Stadium.waveSpeed
    end
    return self.animation:customData(playback)
end

-- Gives every character what it plays now, the only work of the CPU for the clips of the crowd.
function Stadium:playCrowd()
    for index, person in ipairs(self.people) do
        person.instance.customData = self:playbackOf(index, person.place)
    end
    self:setCode(self:source())
end

function Stadium:setCount(count)
    self.count = count
    self:look({bounds = Stadium.boundsOf(Stadium.sides[self.count])})
    if self.animation then
        self:placePeople()
    end
    self:setCode(self:source())
end

function Stadium:setClip(clip)
    self.clip = clip
    self:playCrowd()
end

function Stadium:setTiming(timing)
    self.timing = timing
    self:playCrowd()
end

-- A tap starts a wave at the point of the ground under it.
function Stadium:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if not hit then
        return
    end
    self.origin = hit.point
    self.timing = 'ripple'
    self:set('timing', {selected = 'ripple'})
    self:playCrowd()
end

-- The calls that bake the model and play the crowd, with the values of the controls.
function Stadium:source()
    local clip = self.clip == 'mixed' and 'clips[index % #clips + 1]' or string.format("'%s'", self.clip)
    local timings = {
        own = string.format('fan.customData = crowd:customData({clip = %s, speed = speed, time = start, worldTime = world.time})', clip),
        step = string.format('fan.customData = crowd:customData({clip = %s, worldTime = world.time})', clip),
        ripple = string.format('fan.customData = crowd:customData({clip = %s, time = -distance / %d, worldTime = world.time})', clip, Stadium.waveSpeed),
    }
    return table.concat({
        string.format("local data = graphics3d.bakeVertexAnimationAsync(assets.bytes('%s'), {framesPerSecond = %d, owner = self}):await()", Buddy.path, Stadium.framesPerSecond),
        "local crowd = graphics3d.newVertexAnimation(data, 'buddy crowd')",
        'local materials = {crowd:newMaterial(paint)}',
        string.format('local fan = world:add({mesh = crowd.mesh, materials = materials, transform = m.compose(place)})  -- %s of them.', self.count),
        timings[self.timing],
    }, '\n')
end

function Stadium:hasPendingSteps()
    return self.baking
end

function Stadium:update(dt)
    Stadium.super.update(self, dt)
    if not self.animation then
        self:status(self.baking and 'The clips bake on a worker' or 'The clips did not bake')
        return
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('%d characters, %d draw calls. %d clips in %d KB of frames. Time of the world %.1f s', #self.people, rendering.drawCalls or 0, #self.data.clips, self.data.byteSize // 1024, self:renderWorld().time))
end

-- The distance from a baked vertex to the nearest vertex that the skin of the CPU moved, since a model keeps only the vertices that its triangles draw, in an order of its own.
function Stadium.gapTo(skinned, position)
    local nearest = math.huge
    for place = 1, #skinned, 3 do
        local x, y, z = skinned:get(place, 3)
        x, y, z = x - position.x, y - position.y, z - position.z
        nearest = math.min(nearest, x * x + y * y + z * z)
    end
    return math.sqrt(nearest)
end

-- The baked vertices of a frame of the walk lie where the skin of the CPU puts them in the pose of that moment.
function Stadium:checkFrames()
    local buddy = Buddy()
    local walk
    for _, clip in ipairs(self.data.clips) do
        if clip.name == 'walk' then
            walk = clip
        end
    end
    local time = Stadium.checkedFrame / walk.framesPerSecond
    local pose = animation3d.newPose(buddy.skeleton)
    pose:sample(buddy.clips.walk, time)
    pose:computeModelMatrices()
    local copy = buddy:newCopy()
    buddy:bend(copy, pose, false)

    local gap = 0
    local count = self.data.mesh.vertexCount
    for vertex = 1, count, 397 do
        gap = math.max(gap, Stadium.gapTo(copy.positions, self.data:sample('walk', time, vertex).position))
    end
    local same = count > 0 and count <= #buddy.positions // 3 and gap < Stadium.tolerance
    self.results:set('baked', same and 'pass' or 'fail', 'The baked frames hold the vertices of the skinned pose', string.format('The %d vertices of the walk at %.2f s lie within %.3f mm of the skin on the CPU.', count, time, gap * 1000))
end

return Stadium
