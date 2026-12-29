-- Cinema timelines: one sequence of eight seconds over a small set, the wooden puppet, a door on its hinge, a lamp and two camera nodes. The timeline opens the door, walks the puppet through it while its footsteps play, cuts to the close camera as the march of the puppet blends into a wave, lights the lamp, cuts back to the wide camera as the wave blends into a bow and reports its events as it passes them. The player plays, pauses, stops, scrubs, runs backward and loops the sequence, and the view shows the set from the stage or through the camera of the cut.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local OrbitView = require('harness.orbit-view')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Cinema = haylen.class('CinemaTimeline3D', Stage3D)

Cinema.yaw = math.rad(-28)
Cinema.pitch = math.rad(18)

-- The door turns open by a quarter turn around its hinge, a rotation `x`, `y`, `z`, `w` around up.
Cinema.closed = {0, 0, 0, 1}
Cinema.open = {0, -math.sqrt(0.5), 0, math.sqrt(0.5)}

-- Where the puppet starts behind the door and where it stops in front of it, in meters.
Cinema.from = {0, 0, -2.2}
Cinema.to = {0, 0, 0.4}

-- The light of the lamp once it is on, in candela.
Cinema.lampIntensity = 30

-- The sequence of the set, whose nodes are paths under the root `Set`.
Cinema.sequence = {
    name = 'entrance',
    duration = 8,
    clips = {{node = 'Puppet', segments = {
        {start = 0, duration = 3, clip = 'march'},
        {start = 2.8, duration = 2.9, clip = 'wave', ease = 'sineInOut'},
        {start = 5.4, duration = 2, clip = 'bow', ease = 'sineInOut'},
    }}},
    cameras = {{time = 0, node = 'Cameras/Wide'}, {time = 3, node = 'Cameras/Close'}, {time = 5.4, node = 'Cameras/Wide'}},
    sounds = {{start = 0, duration = 3, node = 'Puppet', sound = 'audio/effects/footstep-1.ogg'}},
    events = {{time = 3, name = 'wave'}, {time = 5.4, name = 'bow'}, {time = 7.4, name = 'curtain'}},
    properties = {
        {node = 'Door/Hinge', property = 'rotation', keys = {{time = 0, value = Cinema.closed}, {time = 0.9, value = Cinema.open, ease = 'cubicOut'}}},
        {node = 'Puppet', property = 'position', keys = {{time = 0, value = Cinema.from}, {time = 3, value = Cinema.to, ease = 'sineInOut'}}},
        {node = 'Puppet', property = 'sound3d.volume', keys = {{time = 2.4, value = 1}, {time = 3, value = 0}}},
        {node = 'Lamp', property = 'light3d.intensity', keys = {{time = 0, value = 0}, {time = 3, value = 0}, {time = 4.2, value = Cinema.lampIntensity, ease = 'quadIn'}}},
    },
}

-- The camera nodes of the cuts: where each stands and the point it looks at, in meters.
Cinema.cameras = {
    {name = 'Wide', at = {2.6, 1.8, 2.8}, target = {0, 0.9, -0.7}},
    {name = 'Close', at = {0.8, 1.45, 2}, target = {0, 1.3, 0.4}},
}

-- The time that the automatic run scrubs to once the sequence ends, where the door stands open and the puppet walks halfway, which the ease of its walk puts at the middle of its way.
Cinema.scrubTime = 1.5

Cinema.loopItems = {{id = 'once', text = 'Once'}, {id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Back and forth'}}
Cinema.speedItems = {{id = '1', text = 'Forward'}, {id = '0.5', text = 'Half speed'}, {id = '-1', text = 'Backward'}}
Cinema.viewItems = {{id = 'stage', text = 'Stage'}, {id = 'cut', text = 'Camera of the cut'}}

function Cinema:enter()
    self.seenFrom = 'stage'
    self.passed = {}
    self.scrubbed = false
    self.results = Results(self.entry.code)

    local world = self:nodesWorld()
    self.tree = nodes3d.tree(world)
    self.stand = self.tree:add({name = 'Set'})
    self.meshes = NodeMeshes(self:renderWorld())
    self:buildPuppet()
    self:buildDoor()
    self:buildLamp()
    self:buildCameras()

    self.timeline = animation3d.newTimeline(Cinema.sequence)
    self.player = animation3d.newTimelinePlayer(self.timeline, self.stand)
    self.player:on('event', function(event) self:passEvent(event) end, {owner = self})
    self.player:on('complete', function() self:complete() end, {owner = self})
    self.player:on('cameraCut', function(cut) self:markCut(cut.camera.name) end, {owner = self})
    self.cutEye = OrbitView.newEye()

    self:ground({size = m.vec2(4.6, 4.6), center = m.vec2(0, -0.7)})
    self:look({yaw = Cinema.yaw, pitch = Cinema.pitch, bounds = m.box3d({-1.4, 0, -2.6}, {1.4, 2.3, 1})})
    self:label({text = 'Door', node = self.door, box = m.box3d({-0.55, 0, -0.1}, {0.55, 2.15, 0.1})})
    self:label({text = 'Lamp', node = self.lamp, size = 0.12})
    self.cameraLabels = {}
    for name, node in pairs(self.cameraNodes) do
        self.cameraLabels[name] = self:label({text = name .. ' camera', node = node, size = 0.15})
    end
    self:markCut(self.player.camera.name)

    self:frame({
        hint = 'One timeline plays the scene: it opens the door, walks the puppet through it while its footsteps play, blends its march into a wave as it cuts to the close camera, lights the lamp and blends into a bow as it cuts back. Play, pause, stop, scrub the time, run it backward or loop it, and watch it from the stage or through the camera of the cut.',
        code = self:source(),
        controls = {
            ui.row{gap = 8,
                ui.button{id = 'play', text = 'Play', onClick = function() self:control('play') end},
                ui.button{id = 'pause', text = 'Pause', onClick = function() self:control('pause') end},
                ui.button{id = 'stop', text = 'Stop', onClick = function() self:control('stop') end},
            },
            ui.formField{label = 'Time of the sequence (s)', ui.slider{id = 'time', min = 0, max = self.timeline.duration, step = 0.1, value = 0, showValue = true, decimals = 1, onChange = function(event) self:scrub(event.value) end}},
            ui.formField{label = 'Direction', ui.stepper{id = 'speed', items = Cinema.speedItems, selected = '1', wrap = true, onChange = function(event) self:setSpeed(tonumber(event.selected)) end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = Cinema.loopItems, selected = 'once', wrap = true, onChange = function(event) self:setLoop(event.selected) end}},
            ui.formField{label = 'View', ui.stepper{id = 'view', items = Cinema.viewItems, selected = self.seenFrom, wrap = true, onChange = function(event) self.seenFrom = event.selected end}},
        },
    })
end

-- The puppet with its animator of the clips of the sequence and the sound component of its footsteps, which the timeline starts and stops.
function Cinema:buildPuppet()
    self.skeleton = Puppet.skeleton()
    self.puppet = self.stand:add({name = 'Puppet', position = m.vec3(Cinema.from[1], Cinema.from[2], Cinema.from[3])})
    self.animator = animation3d.animator(self.puppet:addComponent('animator3d', {clip = 'march'}))
    self.animator.skeleton = self.skeleton
    for name, turns in pairs(Puppet.clips) do
        self.animator:addClip(Puppet.clipOf(name, turns))
    end
    self.footsteps = self.puppet:addComponent('sound3d', {sound = 'audio/effects/footstep-1.ogg', playing = false})
    Puppet.dress(self.puppet, self.meshes, {})
end

-- The frame of the door with its leaf on a hinge node at its left post, which the timeline turns.
function Cinema:buildDoor()
    local wood = parts.material('wood')
    local cream = parts.material('cream')
    self.door = self.stand:add({name = 'Door', position = m.vec3(0, 0, -1.6)})
    self.meshes:add(self.door, shapes.box(1), wood, m.compose({-0.5, 1.05, 0}, nil, {0.1, 2.1, 0.16}))
    self.meshes:add(self.door, shapes.box(1), wood, m.compose({0.5, 1.05, 0}, nil, {0.1, 2.1, 0.16}))
    self.meshes:add(self.door, shapes.box(1), wood, m.compose({0, 2.15, 0}, nil, {1.1, 0.12, 0.16}))
    self.hinge = self.door:add({name = 'Hinge', position = m.vec3(-0.44, 0, 0)})
    self.meshes:add(self.hinge, shapes.box(1), cream, m.compose({0.44, 1.04, 0}, nil, {0.86, 2.04, 0.05}))
    self.meshes:add(self.hinge, shapes.sphere(0.04), parts.material('ink'), m.compose({0.78, 1.0, 0.05}))
end

-- The lamp over the set, a point light component that the timeline turns up, under a shade.
function Cinema:buildLamp()
    self.lamp = self.stand:add({name = 'Lamp', position = m.vec3(0.9, 2.3, -0.6)})
    self.light = self.lamp:addComponent('light3d', {type = 'point', intensity = 0, range = 6, color = {r = 1, g = 0.86, b = 0.66, a = 1}})
    self.meshes:add(self.lamp, shapes.sphere(0.09), parts.material('cream'), m.compose({0, 0, 0}))
    self.meshes:add(self.lamp, parts.cone(), parts.material('coral', {doubleSided = true}), m.compose({0, -0.02, 0}, nil, {0.34, 0.2, 0.34}))
end

-- The camera nodes of the cuts, each turned toward what it frames, with a body and a lens that point along its forward axis.
function Cinema:buildCameras()
    local body = parts.material('ink')
    local lens = parts.material('sun')
    local rig = self.stand:add({name = 'Cameras'})
    self.cameraNodes = {}
    for _, camera in ipairs(Cinema.cameras) do
        local node = rig:add({name = camera.name, position = m.vec3(camera.at[1], camera.at[2], camera.at[3])})
        node:lookAt(m.vec3(camera.target[1], camera.target[2], camera.target[3]))
        self.meshes:add(node, shapes.box(1), body, m.compose({0, 0, 0.04}, nil, {0.16, 0.12, 0.2}))
        self.meshes:add(node, parts.cone(), lens, m.compose({0, 0, -0.06}, m.fromAxisAngle(m.vec3(1, 0, 0), -math.pi / 2), {0.1, 0.1, 0.1}))
        self.cameraNodes[camera.name] = node
    end
end

function Cinema:control(action)
    self.player[action](self.player)
    self:setCode(self:source())
end

function Cinema:scrub(time)
    self.player.time = math.min(time, self.timeline.duration)
    self:setCode(self:source())
end

function Cinema:setSpeed(speed)
    self.player.speed = speed
    self:setCode(self:source())
end

function Cinema:setLoop(loop)
    self.player.loop = loop
    self:setCode(self:source())
end

-- Checks at each event that the sequence shows what it names: the close camera and the wave at the wave, and the wide camera and the bow at the bow.
function Cinema:passEvent(event)
    self.passed[#self.passed + 1] = event.name
    local camera = self.player.camera
    if event.name == 'wave' and self.player.speed > 0 then
        local shown = camera.name == 'Close' and self.animator.clip == 'wave'
        self.results:set('wave', shown and 'pass' or 'fail', 'The wave cuts to the close camera', string.format('At %.2f s the cut shows "%s" and the animator plays "%s".', event.time, camera.name, self.animator.clip))
    elseif event.name == 'bow' and self.player.speed > 0 then
        local shown = camera.name == 'Wide' and self.animator.clip == 'bow'
        self.results:set('bow', shown and 'pass' or 'fail', 'The bow cuts back to the wide camera', string.format('At %.2f s the cut shows "%s" and the animator plays "%s".', event.time, camera.name, self.animator.clip))
    end
end

-- The first end of the sequence checks its last keys and its events, then scrubs back into the walk and plays on from there.
function Cinema:complete()
    if self.scrubbed then
        return
    end

    local position = self.puppet.position
    local intensity = self.light:get('intensity')
    local stopped = position:approximately(m.vec3(Cinema.to[1], Cinema.to[2], Cinema.to[3])) and math.abs(intensity - Cinema.lampIntensity) < 1e-3
    self.results:set('keys', stopped and 'pass' or 'fail', 'The keys end where the sequence ends', string.format('The puppet stops at %.2f m and the lamp shines at %.1f cd.', position.z, intensity))
    local order = table.concat(self.passed, ', ')
    self.results:set('events', order == 'wave, bow, curtain' and 'pass' or 'fail', 'The player reports the events in order', string.format('The player passed %s.', order))

    self.scrubbed = true
    self:scrub(Cinema.scrubTime)
    self:set('time', {value = Cinema.scrubTime})
    local middle = (Cinema.from[3] + Cinema.to[3]) / 2
    local halfway = math.abs(self.puppet.position.z - middle) < 1e-3
    local open = self.hinge.rotation:approximately(m.quat(Cinema.open[1], Cinema.open[2], Cinema.open[3], Cinema.open[4]))
    local silent = not self.footsteps:get('playing')
    self.results:set('scrub', halfway and open and silent and 'pass' or 'fail', 'A scrub shows the sequence at its time in silence', string.format('At %.1f s the puppet stands at %.2f m, the door is %s and the footsteps are %s.', Cinema.scrubTime, self.puppet.position.z, open and 'open' or 'not open', silent and 'silent' or 'playing'))
    self.player:play()
end

-- The calls of the sequence and of the state of its player.
function Cinema:source()
    local lines = {
        'local timeline = animation3d.newTimeline({name = \'entrance\', duration = 8, clips = clips, cameras = cuts, sounds = steps, events = events, properties = keys})',
        'local player = animation3d.newTimelinePlayer(timeline, set)',
        "player:on('event', function(event) print(event.name) end, {owner = self})",
    }
    if self.player then
        lines[#lines + 1] = string.format("player.loop, player.speed = '%s', %g", self.player.loop, self.player.speed)
        lines[#lines + 1] = string.format('player.time = %.1f  -- %s', self.player.time, self.player.paused and 'Paused.' or 'Plays in update with "player:update(dt)".')
    end
    return table.concat(lines, '\n')
end

function Cinema:render()
    self.meshes:place()
    Cinema.super.render(self)
end

-- Draws the set through the camera of the cut while the view takes it, and from the stage otherwise.
function Cinema:drawViews()
    local camera = self.player.camera
    if self.seenFrom ~= 'cut' or not camera then
        Cinema.super.drawViews(self)
        return
    end

    local stage = self.stage
    self.orbit:drawBackdrop(stage)
    if not stage then
        return
    end
    self.cutEye.position = camera.worldPosition
    self.cutEye.rotation = camera.worldRotation
    OrbitView.place(self.cutEye, self.orbit.panes[1].view or stage)
    graphics3d.render(self:renderWorld(), self.cutEye)
end

-- Hears each cut and names the camera node of the cut in its label, so the stage tells which camera the sequence shows.
function Cinema:markCut(cut)
    self.shownCut = cut
    for name, label in pairs(self.cameraLabels) do
        Stage3D.setLabel(label, name == cut and name .. ' camera, the cut' or name .. ' camera')
    end
end

function Cinema:update(dt)
    Cinema.super.update(self, dt)
    self.player:update(dt)

    local time = self.player.time
    if not self.scrubbed and time > 0.5 and time < 2.4 and not self.heard then
        self.heard = true
        local playing = self.footsteps:get('playing')
        self.results:set('sound', playing and 'pass' or 'fail', 'The footsteps play through their segment', string.format('At %.2f s the footsteps are %s.', time, playing and 'playing' or 'silent'))
    end

    -- The first update after the scrub into the walk goes on with the footsteps from the point that matches the time.
    if self.scrubbed and time > Cinema.scrubTime and not self.resumed then
        self.resumed = true
        local startAt = self.footsteps:get('startAt')
        local matches = self.footsteps:get('playing') and math.abs(startAt - time) < 1e-3
        self.results:set('resume', matches and 'pass' or 'fail', 'The footsteps go on from the matching point', string.format('At %.2f s the footsteps play from %.2f s.', time, startAt))
    end

    self:status(string.format('Time %.2f s of %.0f s, cut to the %s camera, clip %s, lamp at %.1f cd%s.', time, self.timeline.duration, self.shownCut, self.animator.clip, self.light:get('intensity'), self.player.finished and ', finished' or ''))
end

return Cinema
