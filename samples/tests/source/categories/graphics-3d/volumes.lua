-- Volumes of values: the scan of a head that shows its skin, its skull or everything at once, by the color and the alpha that each value gets, and that a plane cuts open, next to a fire in an iron bowl, which is a still body of heat whose flames come from noise that rises through it. The person picks what the scan shows, moves and turns the cut, sets the heat and the wildness of the fire, and a tap on the head names the tissue there.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Volumes = haylen.class('Volumes', Stage3D)

local primitives = graphics3d.primitives

Volumes.bounds = m.box3d({-1.35, 0, -0.65}, {1.25, 1.55, 0.65})
Volumes.yaw = math.rad(28)
Volumes.pitch = math.rad(12)

-- The file of the scan, the middle of its box and its size in meters, a head somewhat larger than life.
Volumes.scan = {file = 'graphics-3d/head-scan.ktx2', at = m.vec3(0.7, 0.7, 0), size = m.vec3(1.037, 1.4, 1.296), density = 190}

-- The colors in sRGB of the tissues, which the legend takes too.
Volumes.colors = {skin = '#FFF2B38C', brain = '#FFED9EA6', bone = '#FFF7EDD1', flames = '#FFFF8A1F'}

-- The values from which the tissues start, from the largest down.
Volumes.tissues = {{value = 0.7, name = 'Bone'}, {value = 0.4, name = 'Brain'}, {value = 0.15, name = 'Skin and flesh'}, {value = 0, name = 'Fluid'}}

-- The colors and the alphas of the values for each look of the scan.
Volumes.looks = {
    skin = {{0.12, '#00F2B38C'}, {0.26, '#FFF2B38C'}, {0.36, '#FFD97361'}, {0.5, '#FFED9EA6'}, {0.72, '#FFF7EDD1'}},
    bone = {{0.62, '#00F7EDD1'}, {0.8, '#FFF7EDD1'}},
    through = {{0.1, '#00F29973'}, {0.24, '#05F29973'}, {0.34, '#05F28C66'}, {0.44, '#19ED808C'}, {0.56, '#19ED808C'}, {0.75, '#FFF7EDD1'}},
}
Volumes.shown = {{id = 'skin', text = 'The skin'}, {id = 'bone', text = 'The bones'}, {id = 'through', text = 'Through the skin'}}

-- The fire: where the bowl stands, the box of the heat over it, which stands twice as tall in the world so the noise stretches into tongues, the cells of the heat and the colors from the coolest to the hottest value.
Volumes.fire = {at = m.vec3(-0.85, 0, 0), rim = 0.42, size = m.vec3(0.9, 0.6, 0.9), stretch = 2, width = 32, height = 44, density = 16}
Volumes.flameColors = {{0.3, '#00B01000'}, {0.36, '#60FF3A05'}, {0.46, '#B0FF8A1F'}, {0.62, '#FFFFD070'}}

function Volumes:enter()
    self.results = Results(self.entry.code)
    self.look3d = {shown = 'skin', cut = 0, turn = 20, heat = 2.5, wildness = 1}
    self.time, self.found = 0, 'Tap the head to name the tissue there'
    self:look({bounds = Volumes.bounds, yaw = Volumes.yaw, pitch = Volumes.pitch})
    self:ground()
    self.world = self:renderWorld()
    self:buildBowl()
    self.cuts = self.world:addClipGroup({planes = {self:cutPlane()}})
    self.mark = self.world:addPoints({points = {m.vec3(0, 0, 0)}, size = 16, color = Stage3D.palette.accent.color, depthTest = false, visible = false})
    haylen.spawn(function() self:loadVolumes() end, {owner = self})

    self:legend({{Volumes.colors.skin, 'Skin and flesh'}, {Volumes.colors.brain, 'Brain'}, {Volumes.colors.bone, 'Bone'}, {Volumes.colors.flames, 'Heat'}})
    self:frame({
        hint = 'One file holds every tissue of the head as a number, and the colors decide which numbers show. The fire is a still body of heat, and noise that rises through it makes the flames.',
        code = self:source(),
        act = 'Name the tissue',
        controls = {
            ui.formField{label = 'What the scan shows', ui.stepper{id = 'shown', items = Volumes.shown, selected = self.look3d.shown, wrap = true, onChange = function(event) self:change('shown', event.selected) end}},
            ui.formField{label = 'Cut, in meters from the middle', ui.slider{id = 'cut', min = -0.3, max = 0.7, step = 0.05, value = self.look3d.cut, showValue = true, onChange = function(event) self:change('cut', event.value) end}},
            ui.formField{label = 'Turn of the cut, in degrees', ui.slider{id = 'turn', min = -90, max = 90, step = 5, value = self.look3d.turn, showValue = true, onChange = function(event) self:change('turn', event.value) end}},
            ui.formField{label = 'Glow of the fire', ui.slider{id = 'heat', min = 0, max = 6, step = 0.5, value = self.look3d.heat, showValue = true, onChange = function(event) self:change('heat', event.value) end}},
            ui.formField{label = 'Noise in the fire', ui.slider{id = 'wildness', min = 0, max = 1, step = 0.05, value = self.look3d.wildness, showValue = true, onChange = function(event) self:change('wildness', event.value) end}},
        },
        focus = 'shown',
    })
end

-- An iron bowl on a foot with three logs, and the lamp that stands for the light of the flames.
function Volumes:buildBowl()
    local fire, world = Volumes.fire, self.world
    local rim = fire.rim
    local shape = {m.vec2(0, 0), m.vec2(0.26, 0), m.vec2(0.26, 0.04), m.vec2(0.09, 0.1), m.vec2(0.09, 0.16), m.vec2(0.3, 0.24), m.vec2(0.45, rim), m.vec2(0.41, rim), m.vec2(0.27, 0.29), m.vec2(0, 0.25)}
    local bowl = graphics3d.newMesh(primitives.lathe(shape, {segments = 64, smoothingAngle = math.rad(40)}))
    world:add({mesh = bowl, materials = {self:material('scenery')}, transform = m.compose(fire.at)})
    local log = graphics3d.newMesh(primitives.capsule({radius = 0.055, height = 0.42}))
    for index = 0, 2 do
        local turn = m.fromAxisAngle(m.up(), index * math.pi / 3 + 0.3) * m.fromAxisAngle(m.vec3(0, 0, 1), math.rad(78))
        world:add({mesh = log, materials = {self:material('wood')}, transform = m.compose(fire.at + m.vec3(0, 0.36 + index * 0.05, 0), turn)})
    end
    self.lamp = world:addLight({type = 'point', color = {r = 1, g = 0.55, b = 0.2, a = 1}, intensity = 3, range = 5, position = fire.at + m.vec3(0, rim + 0.35, 0)})
end

-- The points of a transfer function from pairs of a value and a color.
function Volumes.transfer(pairsOfColors)
    local points = {}
    for index, pair in ipairs(pairsOfColors) do
        points[index] = {value = pair[1], color = m.color(pair[2])}
    end
    return points
end

-- A still body of heat, widest above the rim and gone at its tip, whose values fall off slowly to its sides, so the noise finds something to eat everywhere.
function Volumes.heat()
    local width, height = Volumes.fire.width, Volumes.fire.height
    local values = collections.newFloatBuffer(width * width * height)
    local place = 0
    for z = 1, width do
        for y = 1, height do
            local up = (y - 0.5) / height
            local radius = math.max(0.02, 0.2 + 0.3 * m.smoothstep(0, 0.2, up) - 0.42 * up ^ 1.3)
            local level = (1 - 0.38 * up) * m.smoothstep(0, 0.05, up)
            for x = 1, width do
                place = place + 1
                local across, along = (x - 0.5) / width - 0.5, (z - 0.5) / width - 0.5
                local inside = 1 - m.smoothstep(0, 1, math.sqrt(across * across + along * along) / radius)
                values[place] = math.min(1, inside * 1.25) * level
            end
        end
    end
    return values
end

function Volumes:loadVolumes()
    local scan, fire, look = Volumes.scan, Volumes.fire, self.look3d
    local data = assert(assets.loadAsync(scan.file, 'volume3d', {owner = self}):await())
    self.head = self.world:addVolume({
        data = data, size = scan.size, density = scan.density, transfer = Volumes.transfer(Volumes.looks[look.shown]),
        transform = m.compose(scan.at), pickable = true,
    })
    self.head.clipGroup = self.cuts

    local heat = assert(graphics3d.newVolumeDataAsync({width = fire.width, height = fire.height, depth = fire.width, values = Volumes.heat()}, {owner = self}):await())
    self.flames = self.world:addVolume({
        data = heat, size = fire.size, density = fire.density, transfer = Volumes.transfer(Volumes.flameColors), lit = false, emission = look.heat,
        noise = self:noise(),
        transform = m.compose(fire.at + m.vec3(0, fire.rim - 0.12 + fire.size.y * fire.stretch / 2, 0), m.fromAxisAngle(m.up(), 0), m.vec3(1, fire.stretch, 1)),
    })
end

-- The noise rises through the box, whose own meters count before the stretch.
function Volumes:noise()
    return {amount = self.look3d.wildness, frequency = 6.5, speed = m.vec3(0, 0.75, 0), octaves = 4}
end

-- The plane of the cut stands upright, and the side of it that faces away from the turn stays.
function Volumes:cutPlane()
    local turn = math.rad(self.look3d.turn)
    local toward = m.vec3(math.cos(turn), 0, math.sin(turn))
    return m.plane3dFromPoint(-toward, Volumes.scan.at + toward * self.look3d.cut)
end

function Volumes:change(key, value)
    self.look3d[key] = value
    self:setCode(self:source())
    self.cuts.planes = {self:cutPlane()}
    self.mark.visible = false
    if self.head then
        self.head.transfer = Volumes.transfer(Volumes.looks[self.look3d.shown])
    end
    if self.flames then
        self.flames.emission = self.look3d.heat
        self.flames.noise = self:noise()
    end
end

-- The value that the scan holds a little behind the point of a hit, where its tissue is whole.
function Volumes:valueAt(hit, ray)
    local point = hit.point + ray.direction * 0.03 - Volumes.scan.at
    local size = Volumes.scan.size
    return self.head.data:sample(m.vec3(point.x / size.x + 0.5, point.y / size.y + 0.5, point.z / size.z + 0.5))
end

function Volumes:act(ray)
    local hit = self.world:raycast(ray, {camera = self:eye()})
    self.mark.visible = hit ~= nil and hit.part == self.head
    if not self.mark.visible then
        self.found = 'Nothing of the scan lies there'
        return
    end

    self.mark.transform = m.compose(hit.point)
    local value = self:valueAt(hit, ray)
    for _, tissue in ipairs(Volumes.tissues) do
        if value >= tissue.value then
            self.found = string.format('%s, value %.2f', tissue.name, value)
            return
        end
    end
end

-- A ray into the forehead stops at the skin while the skin shows, and goes on to the skull once only the bones do. The planes stay out of its way, since it comes from the side that the cut keeps.
function Volumes:check()
    local ray = m.ray3d(Volumes.scan.at + m.vec3(-0.25, 0.25, 2), m.vec3(0, 0, -1))
    local distances = {}
    for _, name in ipairs({'skin', 'bone'}) do
        self.head.transfer = Volumes.transfer(Volumes.looks[name])
        local hit = self.world:raycast(ray)
        distances[name] = hit and hit.part == self.head and hit.distance
    end
    self.head.transfer = Volumes.transfer(Volumes.looks[self.look3d.shown])
    local works = distances.skin and distances.bone and distances.bone - distances.skin > 0.02
    self.results:set('layers', works and 'pass' or 'fail', 'A ray stops at what the colors show', works and string.format('The skull lies %.0f mm behind the skin.', (distances.bone - distances.skin) * 1000) or 'The ray should meet the skin first and the skull behind it.')
end

function Volumes:hasPendingSteps()
    return not self.checked
end

function Volumes:update(dt)
    Volumes.super.update(self, dt)
    self.time = self.time + dt
    self.lamp.intensity = 1.2 * self.look3d.heat * (1 + 0.12 * math.sin(self.time * 11) + 0.08 * math.sin(self.time * 23.7))
    -- A ray meets a volume only once a frame drew it.
    if self.flames and self:hasDrawn() then
        self.frames = (self.frames or 0) + 1
        if not self.checked and self.frames > 2 then
            self.checked = true
            self:check()
        end
    end
    self:status(self.flames and self.found or 'Loading the scan')
end

-- The calls with the values on the screen.
function Volumes:source()
    local look = self.look3d
    return table.concat({
        string.format("local scan = assets.load('%s', 'volume3d')", Volumes.scan.file),
        string.format('local head = world:addVolume({data = scan, density = %d, transfer = %s})', Volumes.scan.density, look.shown),
        string.format('local toward = m.vec3(math.cos(math.rad(%d)), 0, math.sin(math.rad(%d)))', look.turn, look.turn),
        string.format('head.clipGroup = world:addClipGroup({planes = {m.plane3dFromPoint(-toward, middle + toward * %.2f)}})', look.cut),
        "local heat = graphics3d.newVolumeData({width = 32, height = 44, depth = 32, values = values})",
        string.format('world:addVolume({data = heat, lit = false, emission = %.1f, transfer = flames, noise = {amount = %.2f, frequency = 6.5, speed = {0, 0.75, 0}, octaves = 4}})', look.heat, look.wildness),
        'local hit = world:raycast(camera:ray(x, y))  -- Where half of the light is gone.',
    }, '\n')
end

return Volumes
