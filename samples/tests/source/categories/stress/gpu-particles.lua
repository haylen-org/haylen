-- Particles on the GPU: sand, water or a sheet of cloth that falls over three toys on the plinth of the stage, which compute programs move, collide and draw, so the frame thread only asks for the work. All three find the surfaces of the toys and the plinth in one distance field. The panel picks what falls and how much of it, moves the simulation between the GPU and the CPU, which holds far less, sorts the grains of sand from far to near and turns the collisions with the toys off. A tap pulls the grains to a point, tilts the water toward it or drops the cloth again.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local procedural3d = require('haylen.procedural3d')
local ui = require('haylen.ui')

local Particles = require('categories.graphics-3d.particles')
local Readout = require('categories.stress.readout')
local Stage3D = require('harness.stage3d')
local Tour = require('categories.stress.tour')

local GpuParticles = haylen.class('GpuParticles', Stage3D)

-- What falls over the toys, with the points that each size of the panel makes of it, the most that the CPU moves of it, the word for its points and what a tap does.
GpuParticles.subjects = {
    sand = {rooms = {65536, 262144, 1048576, 2097152}, cpuRoom = 65536, unit = 'grains'},
    water = {rooms = {16384, 65536, 262144, 524288}, cpuRoom = 16384, unit = 'drops'},
    cloth = {rooms = {4096, 16384, 65536, 262144}, cpuRoom = 16384, unit = 'points'},
}
GpuParticles.choices = {{id = 'sand', text = 'Sand'}, {id = 'water', text = 'Water'}, {id = 'cloth', text = 'Cloth'}}
GpuParticles.sizes = {{id = '1', text = 'S'}, {id = '2', text = 'M'}, {id = '3', text = 'L'}, {id = '4', text = 'XL'}}

-- The height that the grains pour from, half the size of the area they pour over and the seconds that they live.
GpuParticles.height = 3.2
GpuParticles.pour = m.vec3(1.8, 0, 1.2)
GpuParticles.lifetime = {2.5, 4.5}

-- The pull of a tap: its strength in meters per second squared, how far it reaches, how high over the point it gathers the grains. Between two pulls it waits far below the plinth, where it reaches no grain.
GpuParticles.pull = 60
GpuParticles.reach = 2.5
GpuParticles.lift = 0.9
GpuParticles.away = m.vec3(0, -1000, 0)

-- The seconds that a pull and a tilt last.
GpuParticles.actTime = 2

-- The tank that holds the water, the layer over the toys that the water starts in, and how hard a tap tilts it, in meters per second squared.
GpuParticles.tank = m.box3d({-2, 0, -1.4}, {2, 2.4, 1.4})
GpuParticles.layer = m.box3d({-2, 1.5, -1.4}, {2, 2.25, 1.4})
GpuParticles.tilt = 5
GpuParticles.gravity = m.vec3(0, -9.81, 0)

-- The size of the sheet of cloth, the height it falls from and the walls far around it.
GpuParticles.sheet = m.vec2(3.4, 2.4)
GpuParticles.drop = 1.8
GpuParticles.walls = m.box3d({-3, 0, -2.4}, {3, 2.4, 2.4})

-- The toys under the shower, each the shape of an edit of the distance field and a mesh of the same size in a color of the palette.
GpuParticles.toys = {
    {material = 'body', edit = {shape = 'sphere', center = m.vec3(-1.15, 0.6, 0.25), radius = 0.6}, mesh = function() return graphics3d.primitives.sphere({radius = 0.6, widthSegments = 64, heightSegments = 32}) end},
    {material = 'soft', edit = {shape = 'box', center = m.vec3(0.3, 0.45, -0.6), rotation = m.fromAxisAngle({0, 1, 0}, 0.5), size = m.vec3(0.9, 0.9, 0.9), rounding = 0.08}, mesh = function() return graphics3d.primitives.roundedBox({size = m.vec3(0.9, 0.9, 0.9), radius = 0.08, segments = 6}) end},
    {material = 'good', edit = {shape = 'capsule', center = m.vec3(1, 0.35, 0.65), rotation = m.fromAxisAngle({0, 0, 1}, math.pi / 2), radius = 0.35, height = 1.6}, mesh = function() return graphics3d.primitives.capsule({radius = 0.35, height = 1.6, radialSegments = 48, capSegments = 16}) end},
}

function GpuParticles:enter()
    self:look({bounds = m.box3d({-2, 0, -1.4}, {2, GpuParticles.height, 1.4})})
    self:ground()
    self.support = particles3d.support()
    self.subject = 'sand'
    self.size = 2
    self.onGpu = true
    self.sorted = false
    self.colliding = true
    self.actLeft = 0
    self:placeToys()
    self:drawTank()
    self:start()

    self.readout = Readout(self, {
        {id = 'particles', label = 'Points that move'},
        {id = 'room', label = 'Room for them'},
        {id = 'place', label = 'Simulated on'},
        {id = 'movingTime', label = 'Frame thread for them'},
        {id = 'drawingTime', label = 'Drawing the frame'},
    })
    self:showCode()
    self:frame({
        hint = self:describe(),
        act = 'Pull the sand, tilt the water or drop the cloth again',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'What falls over the toys', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'subject', items = GpuParticles.choices, selected = self.subject, onChange = function(event) self:setSubject(event.selected) end},
            ui.label{text = 'How much of it', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'size', items = GpuParticles.sizes, selected = tostring(self.size), onChange = function(event) self:setSize(tonumber(event.selected)) end},
            ui.toggle{id = 'onGpu', text = 'Simulate on the GPU', checked = true, onChange = function(event) self:setOnGpu(event.checked) end},
            ui.toggle{id = 'sorted', text = 'Sort the sand from far to near', checked = false, onChange = function(event) self:setSorted(event.checked) end},
            ui.toggle{id = 'colliding', text = 'Collide with the toys', checked = true, onChange = function(event) self:setColliding(event.checked) end},
        },
    })
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The hint of the test, which on a device that cannot simulate on the GPU says what it lacks.
function GpuParticles:describe()
    local hint = 'Compute programs move the sand, the water and the cloth and find the toys in a distance field, so the frame thread takes the same time for a few points and for millions, while the CPU moves each one itself and holds far fewer.'
    if self.support.state == 'supported' then
        return hint
    end
    return hint .. ' This device simulates on the CPU: ' .. self.support.reason
end

-- The steps of the tour of the automatic run: the sand up to a million grains with its sort, a pull and the shower through the toys, then the water and the cloth, each acted on, and all of it on the CPU.
function GpuParticles:tourSteps()
    return {
        self:tourStep(function() self:setSize(3) end),
        self:tourStep(function() self:actAt(m.vec3(0, 0, 0)) end),
        self:tourStep(function() self:setSorted(true) end),
        self:tourStep(function() self:setColliding(false) end),
        self:tourStep(function() self:setColliding(true) end),
        self:tourStep(function() self:setSubject('water') end),
        self:tourStep(function() self:actAt(m.vec3(1, 0, 0)) end),
        self:tourStep(function() self:setSubject('cloth') end),
        self:tourStep(function() self:actAt(m.vec3(0, 0, 0)) end),
        self:tourStep(function() self:setOnGpu(false) end),
        self:tourStep(function() self:setSubject('water') end),
        self:tourStep(function() self:setSubject('sand') end),
    }
end

-- A step of the tour that makes the change and describes the load it set.
function GpuParticles:tourStep(change)
    return function()
        change()
        return string.format('room for %s %s of %s on the %s, collisions %s', Readout.count(self:room()), GpuParticles.subjects[self.subject].unit, self.subject, self:place(), self.colliding and 'on' or 'off')
    end
end

-- Stands the toys on the plinth and builds the distance field that holds them and the top of the plinth, which reaches to its edges.
function GpuParticles:placeToys()
    local world = self:renderWorld()
    local edits = {{shape = 'plane'}}
    for index, toy in ipairs(GpuParticles.toys) do
        local edit = toy.edit
        world:add({mesh = graphics3d.newMesh(toy.mesh()), materials = {self:material(toy.material)}, transform = m.compose(edit.center, edit.rotation or m.quat())})
        edits[index + 1] = edit
    end
    self.field = procedural3d.newDistanceField({width = 118, height = 42, depth = 98, spacing = 0.06, origin = {-3.51, -0.42, -2.91}, band = 0.4, edits = edits})
end

-- Draws the edges of the tank, which show where the water stands against walls that nobody sees.
function GpuParticles:drawTank()
    local tank = GpuParticles.tank
    local points = graphics3d.primitives.lineBox({size = tank.max - tank.min})
    self.edges = self:renderWorld():addLines({points = points, segments = true, width = 1.5, color = m.color('#B3FFFFFF'), transform = m.compose((tank.min + tank.max) * 0.5)})
end

-- The points that the panel asks for where they move now.
function GpuParticles:room()
    local subject = GpuParticles.subjects[self.subject]
    local room = subject.rooms[self.size]
    if not self.onGpu or self.support.state ~= 'supported' then
        return math.min(room, subject.cpuRoom)
    end
    return self.subject == 'sand' and math.min(room, self.support.maxParticles) or room
end

function GpuParticles:place()
    return self.falling.simulation == 'gpu' and 'GPU' or 'CPU'
end

function GpuParticles:simulation()
    return self.onGpu and 'gpu' or 'cpu'
end

-- The grains that pour each second, which fill the room of the emitter as the first ones end.
function GpuParticles:rate()
    return self:room() // ((GpuParticles.lifetime[1] + GpuParticles.lifetime[2]) / 2)
end

-- The radius of a drop, with which the water of the room fills its layer.
function GpuParticles:radius()
    local size = GpuParticles.layer.max - GpuParticles.layer.min
    return (size.x * size.y * size.z / self:room()) ^ (1 / 3) / 2
end

-- The vertices along each side of the sheet.
function GpuParticles:side()
    return math.floor(math.sqrt(self:room()) + 0.5)
end

-- The options of the emitter that the panel changes.
function GpuParticles:sandChoices()
    return {
        simulation = self:simulation(),
        maxParticles = self:room(),
        rate = self:rate(),
        particleOrder = self.sorted and 'farthestFirst' or 'oldestFirst',
        collision = {type = self.colliding and 'field' or 'none', bounce = 0.25, friction = 0.1},
    }
end

-- Puts what the panel chose over the toys in place of what fell there before.
function GpuParticles:start()
    local world = self:renderWorld()
    if self.shown then
        world:remove(self.shown)
    end
    self.actLeft = 0
    if self.subject == 'sand' then
        self.falling = self:makeSand()
        self.shown = world:add(self.falling)
    else
        local water = self.subject == 'water'
        self.falling = water and self:makeWater() or self:makeCloth()
        self.shown = world:add({mesh = self.falling.mesh, materials = {water and self:material('water') or self:material('accent', {doubleSided = true})}})
    end
    self.edges.visible = self.subject == 'water'
    self:collide()
end

-- Gives what falls the toys and the plinth, or nothing. The box around the water and the cloth still holds them on the plinth.
function GpuParticles:collide()
    self.falling:setCollisionField(self.colliding and self.field or nil)
end

-- Makes the emitter over the toys. Its grains take one of four tones of sand and shrink away at the end of their lives.
function GpuParticles:makeSand()
    local options = self:sandChoices()
    options.seed = 13
    options.lifetime = GpuParticles.lifetime
    options.shape = 'box'
    options.shapeSize = GpuParticles.pour
    options.direction = m.vec3(0, -1, 0)
    options.speed = {0, 1}
    options.spread = 0.3
    options.gravity = m.vec3(0, -9.81, 0)
    options.attractors = {{position = GpuParticles.away, strength = GpuParticles.pull, radius = GpuParticles.reach, space = 'world'}}
    options.startSize = {0.012, 0.02}
    options.endSize = 0
    options.sizeCurve = 'quartIn'
    options.texture = Particles.blob(32, 0)
    options.tints = {m.color('#FFFFC93C'), m.color('#FFF2A93B'), m.color('#FFE88B2E'), m.color('#FFFFE08A')}
    options.lit = true
    local sand = particles3d.newEmitter(options)
    sand.position = m.vec3(0, GpuParticles.height, 0)
    return sand
end

function GpuParticles:makeWater()
    local water = particles3d.newFluid({box = GpuParticles.tank, radius = self:radius(), maxParticles = self:room(), simulation = self:simulation()})
    water:fill(GpuParticles.layer)
    return water
end

function GpuParticles:makeCloth()
    local segments = self:side() - 1
    local sheet = graphics3d.primitives.plane({size = GpuParticles.sheet, widthSegments = segments, depthSegments = segments})
    return particles3d.newCloth(sheet, {position = m.vec3(0, GpuParticles.drop, 0), box = GpuParticles.walls, simulation = self:simulation()})
end

function GpuParticles:setSubject(subject)
    self.subject = subject
    self.readout:set('subject', 'selected', subject)
    self:start()
    self:showCode()
end

function GpuParticles:setSize(size)
    self.size = size
    self.readout:set('size', 'selected', tostring(size))
    self:start()
    self:showCode()
end

function GpuParticles:setOnGpu(enabled)
    self.onGpu = enabled
    self.readout:set('onGpu', 'checked', enabled)
    self:start()
    self:showCode()
end

function GpuParticles:setSorted(enabled)
    self.sorted = enabled
    self.readout:set('sorted', 'checked', enabled)
    self:configureSand()
end

function GpuParticles:setColliding(enabled)
    self.colliding = enabled
    self.readout:set('colliding', 'checked', enabled)
    self:collide()
    self:configureSand()
end

-- Changes the options of the sand while it pours.
function GpuParticles:configureSand()
    if self.subject == 'sand' then
        self.falling:configure(self:sandChoices())
    end
    self:showCode()
end

-- Pulls the sand together over the point or tilts the water toward it for a moment, or drops the cloth again.
function GpuParticles:actAt(point)
    self.actLeft = GpuParticles.actTime
    if self.subject == 'sand' then
        self.falling:setAttractor(1, point + m.vec3(0, GpuParticles.lift, 0))
    elseif self.subject == 'water' then
        local way = m.vec3(point.x, 0, point.z)
        self.falling.gravity = GpuParticles.gravity + (way:isZero() and way or way:normalized() * GpuParticles.tilt)
    else
        self.falling:restart()
    end
end

function GpuParticles:endAct()
    if self.subject == 'sand' then
        self.falling:setAttractor(1, GpuParticles.away)
    elseif self.subject == 'water' then
        self.falling.gravity = GpuParticles.gravity
    end
end

-- A tap acts at the toy or the part of the plinth under it.
function GpuParticles:act(ray)
    local hit = self.field:raycast(ray)
    if hit then
        self:actAt(hit.point)
    end
end

function GpuParticles:showCode()
    self:setCode(table.concat(self:codeLines(), '\n'))
end

function GpuParticles:codeLines()
    local field = self.colliding and 'toys' or 'nil'
    if self.subject == 'water' then
        return {
            string.format("local water = particles3d.newFluid({simulation = '%s', radius = %.3f, maxParticles = %d,", self:simulation(), self:radius(), self:room()),
            '    box = {{-2, 0, -1.4}, {2, 2.4, 1.4}}})',
            'water:fill({{-2, 1.5, -1.4}, {2, 2.25, 1.4}})',
            string.format('water:setCollisionField(%s)', field),
            'water:update(dt)',
        }
    elseif self.subject == 'cloth' then
        local segments = self:side() - 1
        return {
            string.format('local sheet = graphics3d.primitives.plane({size = m.vec2(3.4, 2.4), widthSegments = %d, depthSegments = %d})', segments, segments),
            string.format("local cloth = particles3d.newCloth(sheet, {simulation = '%s', position = {0, 1.8, 0},", self:simulation()),
            '    box = {{-3, 0, -2.4}, {3, 2.4, 2.4}}})',
            string.format('cloth:setCollisionField(%s)', field),
            'cloth:update(dt)',
        }
    end
    return {
        string.format("local sand = particles3d.newEmitter({simulation = '%s', maxParticles = %d, rate = %d,", self:simulation(), self:room(), self:rate()),
        "    lifetime = {2.5, 4.5}, shape = 'box', shapeSize = {1.8, 0, 1.2}, gravity = {0, -9.81, 0},",
        string.format("    particleOrder = '%s', collision = {type = '%s', bounce = 0.25, friction = 0.1}})", self.sorted and 'farthestFirst' or 'oldestFirst', self.colliding and 'field' or 'none'),
        string.format('sand:setCollisionField(%s)', field),
        'sand:update(dt)',
    }
end

function GpuParticles:update(dt)
    GpuParticles.super.update(self, dt)
    if self.actLeft > 0 then
        self.actLeft = self.actLeft - dt
        if self.actLeft <= 0 then
            self:endAct()
        end
    end
    debugging.beginScope('moving')
    self.falling:update(dt)
    debugging.endScope()

    if self.readout:update(dt) then
        local readout = self.readout
        local place = self:place()
        local count = Readout.count(self.subject == 'cloth' and self.falling.pointCount or self.falling.count)
        readout:show('particles', count)
        readout:show('room', Readout.count(self:room()))
        readout:show('place', place)
        readout:show('movingTime', Readout.milliseconds(Readout.scope('moving')))
        readout:show('drawingTime', Readout.milliseconds(Readout.scope('submit')))
        self:status(string.format('%s %s of %s on the %s, at %.0f frames per second.', count, GpuParticles.subjects[self.subject].unit, self.subject, place, readout.stats.frame.fps))
    end
end

return GpuParticles
