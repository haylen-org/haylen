-- Clips and players: a jelly cube hops around four lily pads on a pond, played by a clip player from one clip of tracks made in Lua: its position by the interpolation the person picks, its turn, its squash and stretch, the glow of a firefly, its mood as a string that steps and a landing event at each pad, which ripples the water. The person drags the pads, which builds the clip again, and sets the speed, the loop mode, the pause and the time. Beads mark the keys of the position track and dots its curve.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')

local ClipsPlayers = haylen.class('ClipsPlayers3D', Stage3D)

ClipsPlayers.yaw = math.rad(-20)
ClipsPlayers.pitch = math.rad(34)

ClipsPlayers.interpolations = {{id = 'cubicSpline', text = 'Cubic spline'}, {id = 'bezier', text = 'Bezier'}, {id = 'linear', text = 'Linear'}, {id = 'step', text = 'Step'}}
ClipsPlayers.loops = {{id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Ping-pong'}, {id = 'once', text = 'Once'}}

-- The seconds of one hop, the height of its top, the speed it lands and takes off at, and the moods it has on each pad in turn.
ClipsPlayers.hopTime = 1
ClipsPlayers.hopHeight = 1
ClipsPlayers.landingSpeed = 4
ClipsPlayers.moods = {'calm', 'happy', 'proud', 'sleepy'}

-- The box of the pond with the hops over it, which the camera frames, and the radius of a pad.
ClipsPlayers.bounds = m.box3d({-2.8, 0, -2.8}, {2.8, 1.4, 2.8})
ClipsPlayers.padRadius = 0.45

-- The height of the top of a pad, how many dots trace the curve of the position track, and how long a ripple grows.
ClipsPlayers.padTop = 0.06
ClipsPlayers.curveDots = 96
ClipsPlayers.rippleTime = 0.9

function ClipsPlayers:enter()
    self.interpolation = 'cubicSpline'
    self.landings = 0
    self.shownTime = 0
    self.results = Results(self.entry.code)
    self.ripples = {}
    self.pads = {}
    for index = 1, 4 do
        local angle = (index - 1) * math.pi / 2 + math.pi / 4
        self.pads[index] = m.vec3(math.cos(angle) * 1.6, 0, math.sin(angle) * 1.6)
    end

    self:look({bounds = ClipsPlayers.bounds})
    self:ground()
    local world = self:renderWorld()
    local disc = parts.cylinder()
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1, widthSegments = 48, heightSegments = 24}))
    world:add({mesh = disc, materials = {parts.material('pond', {roughness = 0.15})}, transform = m.compose({0, 0.005, 0}, nil, {5.6, 0.01, 5.6})})
    local leaf = parts.material('leaf')
    self.padInstances = {}
    for index = 1, 4 do
        self.padInstances[index] = world:add({mesh = disc, materials = {leaf}})
    end
    self.body = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.12, segments = 4})), materials = {parts.material('mint', {roughness = 0.3})}})
    local ink = parts.material('ink')
    self.eyes = {world:add({mesh = sphere, materials = {ink}}), world:add({mesh = sphere, materials = {ink}})}
    local bead = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.sun})
    local dot = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.cream})
    self.beads, self.dots = {}, {}
    for index = 1, ClipsPlayers.curveDots do
        self.dots[index] = world:add({mesh = sphere, materials = {dot}, castsShadows = false})
    end
    self.beadMesh, self.beadMaterial = sphere, bead
    local water = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 1, b = 1, a = 0.6}, alphaMode = 'blend'})
    for index = 1, 4 do
        self.ripples[index] = {instance = world:add({mesh = disc, materials = {water}, castsShadows = false, visible = false}), age = math.huge}
    end
    self.firefly = world:addLight({type = 'point', color = {r = 1, g = 0.85, b = 0.4, a = 1}, intensity = 3, range = 5, position = m.vec3(0, 1.6, 0)})
    self.fireflyBody = world:add({mesh = sphere, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.sun})}, castsShadows = false, transform = m.compose({0, 1.6, 0}, nil, {0.07, 0.07, 0.07})})

    self.player = animation3d.newClipPlayer(self:buildClip(), {loop = 'loop'})
    self.player:on('event', function(event) self:land(event.data.pad) end, {owner = self})
    self.player:on('complete', function() self:log('The clip played once to its end.') end, {owner = self})
    self:placeKeys()

    for index = 1, 4 do
        self:addHandle({id = 'pad' .. index, text = 'Pad ' .. index, color = Test.green, size = ClipsPlayers.padRadius, box = m.box3d({-2.6, 0, -2.6}, {2.6, 0, 2.6}), get = function() return self.pads[index] end, set = function(point) self:movePad(index, point) end})
    end
    self:frame({
        hint = 'One clip of tracks moves, turns and squashes the cube, steps its mood, glows the firefly and reports each landing. The beads mark the keys of its position.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Interpolation of the position', ui.stepper{id = 'interpolation', items = ClipsPlayers.interpolations, selected = self.interpolation, wrap = true, onChange = function(event) self:setInterpolation(event.value) end}},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = -2, max = 2, step = 0.25, value = 1, showValue = true, onChange = function(event) self.player.speed = event.value end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = ClipsPlayers.loops, selected = 'loop', wrap = true, onChange = function(event) self.player.loop = event.value end}},
            ui.formField{label = 'Time, in seconds', ui.slider{id = 'time', min = 0, max = 4, value = 0, showValue = true, onChange = function(event) self.player.time = event.value end}},
            ui.toggle{id = 'paused', text = 'Paused', checked = false, onChange = function(event) self.player.paused = event.checked end},
            ui.button{id = 'restart', text = 'Play from the start', onClick = function() self:restart() end},
        },
    })
end

-- The time of each key of the position track: a pad, then the top of the hop to the next pad, around the four pads and back to the first.
function ClipsPlayers:keyTimes()
    local times = {}
    for key = 0, 8 do
        times[#times + 1] = key * ClipsPlayers.hopTime / 2
    end
    return times
end

-- The place and the velocity of each key: on a pad the cube lands falling and leaves rising, and at the top it flies level.
function ClipsPlayers:keyStates()
    local states = {}
    for key = 0, 8 do
        local hop = key // 2
        local from, to = self.pads[hop % 4 + 1], self.pads[(hop + 1) % 4 + 1]
        if key % 2 == 0 then
            local before, after = self.pads[(hop + 3) % 4 + 1], to
            local level = (after - before) * (0.5 / ClipsPlayers.hopTime)
            states[#states + 1] = {at = from + m.vec3(0, ClipsPlayers.padTop, 0), into = level + m.vec3(0, -ClipsPlayers.landingSpeed, 0), out = level + m.vec3(0, ClipsPlayers.landingSpeed, 0)}
        else
            local level = (to - from) / ClipsPlayers.hopTime
            local top = (from + to) * 0.5 + m.vec3(0, ClipsPlayers.padTop + ClipsPlayers.hopHeight, 0)
            states[#states + 1] = {at = top, into = level, out = level}
        end
    end
    return states
end

-- The position track in the interpolation that the person picks: values alone for steps and lines, each value between its tangents for a cubic spline, and a handle a third of the way to each next key for a Bezier curve.
function ClipsPlayers:positionTrack()
    local times, states = self:keyTimes(), self:keyStates()
    local values, handles = {}, nil
    if self.interpolation == 'cubicSpline' then
        for _, state in ipairs(states) do
            for _, vector in ipairs({state.into, state.at, state.out}) do
                values[#values + 1], values[#values + 2], values[#values + 3] = vector.x, vector.y, vector.z
            end
        end
    else
        for _, state in ipairs(states) do
            values[#values + 1], values[#values + 2], values[#values + 3] = state.at.x, state.at.y, state.at.z
        end
    end
    if self.interpolation == 'bezier' then
        handles = {}
        local third = ClipsPlayers.hopTime / 6
        for key, state in ipairs(states) do
            local inTime = key > 1 and -third or 0
            local outTime = key < #states and third or 0
            for _, axis in ipairs({'x', 'y', 'z'}) do
                handles[#handles + 1], handles[#handles + 2] = inTime, state.into[axis] * inTime
                handles[#handles + 1], handles[#handles + 2] = outTime, state.out[axis] * outTime
            end
        end
    end
    return animation3d.newTrack({target = 'Hopper', property = 'position', type = 'vec3', interpolation = self.interpolation, times = times, values = values, handles = handles})
end

-- The cube faces each hop from just after it takes off until just before it lands, and turns to the next hop on the pad, back to the first one at the end of the clip.
function ClipsPlayers:turnTrack()
    local times, values = {}, {}
    local last = nil
    for hop = 0, 4 do
        local from, to = self.pads[hop % 4 + 1], self.pads[(hop + 1) % 4 + 1]
        local ahead = m.vec3(to.x - from.x, 0, to.z - from.z)
        local facing = ahead:length() > 1.0e-3 and m.lookRotation(-ahead:normalized()) or m.quat()
        if last and last:dot(facing) < 0 then
            facing = m.quat(-facing.x, -facing.y, -facing.z, -facing.w)
        end
        last = facing
        for _, share in ipairs(hop < 4 and {0.1, 0.88} or {0}) do
            times[#times + 1] = (hop + share) * ClipsPlayers.hopTime
            values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = facing.x, facing.y, facing.z, facing.w
        end
    end
    return animation3d.newTrack({target = 'Hopper', property = 'rotation', type = 'quat', times = times, values = values})
end

-- Squashed as it lands, stretched as it takes off and as it falls, round at the top.
function ClipsPlayers.squashTrack()
    local shapesOfHop = {{0, 1.3, 0.7}, {0.12, 0.88, 1.18}, {0.5, 1, 1}, {0.88, 0.92, 1.1}}
    local times, values = {}, {}
    for hop = 0, 3 do
        for _, key in ipairs(shapesOfHop) do
            times[#times + 1] = (hop + key[1]) * ClipsPlayers.hopTime
            values[#values + 1], values[#values + 2], values[#values + 3] = key[2], key[3], key[2]
        end
    end
    times[#times + 1] = 4 * ClipsPlayers.hopTime
    values[#values + 1], values[#values + 2], values[#values + 3] = 1.3, 0.7, 1.3
    return animation3d.newTrack({target = 'Hopper', property = 'scale', type = 'vec3', times = times, values = values})
end

function ClipsPlayers:buildClip()
    local glowTimes, glowValues, moodTimes, events = {}, {}, {}, {}
    for hop = 0, 4 do
        glowTimes[#glowTimes + 1], glowValues[#glowValues + 1] = hop * ClipsPlayers.hopTime, 2
        if hop < 4 then
            glowTimes[#glowTimes + 1], glowValues[#glowValues + 1] = (hop + 0.5) * ClipsPlayers.hopTime, 14
            moodTimes[#moodTimes + 1] = hop * ClipsPlayers.hopTime
            events[#events + 1] = {time = (hop + 1) * ClipsPlayers.hopTime, name = 'land', data = {pad = (hop + 1) % 4 + 1}}
        end
    end
    return animation3d.newClip({
        name = 'hop',
        tracks = {
            self:positionTrack(),
            self:turnTrack(),
            ClipsPlayers.squashTrack(),
            animation3d.newTrack({target = 'Firefly', property = 'light.intensity', times = glowTimes, values = glowValues}),
            animation3d.newTrack({target = 'Hopper', property = 'mood', type = 'string', interpolation = 'step', times = moodTimes, strings = ClipsPlayers.moods}),
        },
        events = events,
    })
end

-- Builds the clip again with the pads where they are, and goes on from the time the player was at.
function ClipsPlayers:rebuild()
    local time, paused = self.player.time, self.player.paused
    self.player.clip = self:buildClip()
    self.player.time = time
    self.player.paused = paused
    self:placeKeys()
end

function ClipsPlayers:setInterpolation(value)
    self.interpolation = value
    self:rebuild()
end

function ClipsPlayers:movePad(index, point)
    self.pads[index] = m.vec3(point.x, 0, point.z)
    self:rebuild()
end

function ClipsPlayers:restart()
    local player = self.player
    player.time = player.speed < 0 and player.clip.duration or 0
    self.landings = 0
end

-- A bead on every key of the position track, and dots along its curve, so the shape of the interpolation shows even while the cube stands still.
function ClipsPlayers:placeKeys()
    local track = self.player.clip:track('Hopper', 'position')
    local world = self:renderWorld()
    local times = track:times()
    for index = 1, #times do
        local bead = self.beads[index]
        if not bead then
            bead = world:add({mesh = self.beadMesh, materials = {self.beadMaterial}, castsShadows = false})
            self.beads[index] = bead
        end
        bead.transform = m.compose(track:sample(times[index]), nil, {0.06, 0.06, 0.06})
    end
    for index, dot in ipairs(self.dots) do
        local time = (index - 1) / (#self.dots - 1) * track.endTime
        dot.transform = m.compose(track:sample(time), nil, {0.025, 0.025, 0.025})
    end
end

-- A landing ripples the water around its pad and counts.
function ClipsPlayers:land(pad)
    self.landings = self.landings + 1
    if self.landings == 1 then
        self.results:set('landing', pad == 2 and 'pass' or 'fail', 'The player reports the landing event of the clip', string.format('The first landing came at pad %d, the pad of the event at 1 second.', pad))
    end
    local ripple = self.ripples[pad]
    ripple.age = 0
    ripple.center = self.pads[pad]
end

function ClipsPlayers:placeScene(dt)
    local player = self.player
    local at = player:value('Hopper', 'position')
    local turn = player:value('Hopper', 'rotation')
    local squash = player:value('Hopper', 'scale')
    local hopper = m.compose(at, turn, squash)
    self.body.transform = hopper * m.compose({0, 0.25, 0}, nil, {0.5, 0.5, 0.5})
    local sleepy = player:value('Hopper', 'mood') == 'sleepy'
    for side, eye in ipairs(self.eyes) do
        local x = side == 1 and 0.11 or -0.11
        eye.transform = hopper * m.compose({x, 0.34, 0.25}, nil, {0.05, sleepy and 0.012 or 0.06, 0.03})
    end
    self.firefly.intensity = player:value('Firefly', 'light.intensity')

    for index, pad in ipairs(self.pads) do
        self.padInstances[index].transform = m.compose(pad + m.vec3(0, ClipsPlayers.padTop / 2, 0), nil, {0.9, ClipsPlayers.padTop, 0.9})
    end
    for _, ripple in ipairs(self.ripples) do
        ripple.age = ripple.age + dt
        local share = ripple.age / ClipsPlayers.rippleTime
        ripple.instance.visible = share < 1
        if share < 1 then
            local size = 0.9 + share * 1.6
            ripple.instance.transform = m.compose(ripple.center + m.vec3(0, 0.012, 0), nil, {size, 0.004, size})
            ripple.instance.tint = {r = 1, g = 1, b = 1, a = 1 - share}
        end
    end
end

-- The calls that make the clip and play it, with the values of the controls.
function ClipsPlayers:source()
    local player = self.player
    local lines = {
        string.format("local hop = animation3d.newTrack({target = 'Hopper', property = 'position', type = 'vec3', interpolation = '%s', times = times, values = values})", self.interpolation),
        "local clip = animation3d.newClip({name = 'hop', tracks = {hop, turn, squash, glow, mood}, events = landings})",
        string.format("local player = animation3d.newClipPlayer(clip, {loop = '%s', speed = %.2f, paused = %s})", player.loop, player.speed, tostring(player.paused)),
        "player:on('event', function(event) ripple(event.data.pad) end, {owner = self})",
        'player:update(dt)',
        "hopper.transform = m.compose(player:value('Hopper', 'position'), player:value('Hopper', 'rotation'), player:value('Hopper', 'scale'))",
    }
    return table.concat(lines, '\n')
end

function ClipsPlayers:update(dt)
    ClipsPlayers.super.update(self, dt)
    local player = self.player
    player:update(dt)
    self:placeScene(dt)
    if math.abs(player.time - self.shownTime) >= 0.01 then
        self.shownTime = player.time
        self.gui:set('time', {value = player.time})
    end
    self:setCode(self:source())
    local track = player.clip:track('Hopper', 'position')
    self:status(string.format('Time %.2f of %.2f s, speed %.2f, %s. Position keys %d, mood %s, landings %d, finished %s.', player.time, player.clip.duration, player.speed, player.loop, track.keyCount, player:value('Hopper', 'mood'), self.landings, player.finished and 'yes' or 'no'))
end

return ClipsPlayers
