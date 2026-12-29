-- Lagoon: an islet with a windmill in clear shallow water over a sandy bed, around which a work boat with a dry hold circles and leaves its wake. The person looks at it from the shore, with the camera half under the water and from a dive, picks what the water mirrors, turns the net of light on the bed on and off, moors the boat and stops the time, which holds the waves, the wake, the light, the boat and the sails still at once.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Models = require('harness.models')
local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')

local Lagoon = haylen.class('Lagoon', Test)

Lagoon.views = {{id = 'shore', text = 'From the shore'}, {id = 'waterline', text = 'At the water line'}, {id = 'dive', text = 'Under water'}}
Lagoon.mirrors = {{id = 'planar', text = 'The whole world'}, {id = 'screen', text = 'What the view shows'}, {id = 'sky', text = 'The sky alone'}}

-- Where the camera of each view stands and the point that it looks at.
Lagoon.eyes = {
    shore = {at = m.vec3(3.4, 2.5, 11.4), toward = m.vec3(-1.6, 0.2, -3)},
    waterline = {at = m.vec3(4.2, 0, 7.4), toward = m.vec3(-3, 0.2, -5)},
    dive = {at = m.vec3(4.6, -1.1, 6.2), toward = m.vec3(-2, -1.3, -4)},
}

-- How far the bed and the water reach from the middle of the lagoon, the cells around each ring of both and the place of the near plane of the camera, whose height the waves cross in the view at the water line.
Lagoon.reach = 150
Lagoon.bedSegments = 96
Lagoon.waterSegments = 128
Lagoon.nearPlane = 0.2

-- The depth of the bed, the islet with its middle, its flat top and the foot of its slope, and the shore that rises toward the camera, all in meters.
Lagoon.depth = 2.4
Lagoon.islet = {center = m.vec2(-4.4, -5.6), top = 0.7, flat = 2, foot = 7}
Lagoon.shore = {from = 6.5, to = 13, top = 0.7}

-- The circle that the boat runs along, with its speed in radians per second, and the hold that stays dry, whose box stands in the boat.
Lagoon.course = {center = m.vec3(2.6, 0, -0.6), radius = 3, speed = 0.4}
Lagoon.hold = {center = m.vec3(0, 0.1, 0), halfExtents = m.vec3(0.7, 0.25, 0.45)}

-- The rocks around the islet and on the bed, each with its place along `x` and `z`, its size and its turn, and the crates that sank.
Lagoon.rocks = {{-1.2, -3.4, 0.8, 0.4}, {-2.4, -1.6, 0.55, 1.9}, {-7.8, -2.6, 1.1, 2.6}, {0.6, 2.6, 0.5, 0.9}, {-1.8, 3.4, 0.7, 4}, {6.6, 1.8, 0.9, 5.2}}
Lagoon.crates = {{1.8, 4.2, 0.5}, {2.5, 4.6, 1.4}, {-0.4, 1.4, 2.2}}

Lagoon.code = [[
local surface = graphics3d.newMaterial({preset = 'water', alphaMode = 'opaque', transmission = 1, doubleSided = true})
local lagoon = world:addWater({material = surface, waves = waves, level = 0, reflections = 'planar', caustics = true})
lagoon.pushers = {{center = boat, radius = 0.8, depth = 0.12}}  -- In every frame, for the wake.
lagoon.exclusions = {m.obb3d(hold, turn, {0.7, 0.25, 0.45})}  -- The hold of the boat stays dry.
print(lagoon:support().reflections.state, lagoon:support().caustics.state)]]

function Lagoon:enter()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.noise = m.noise3d(7)
    self.sailing = true
    self:light()
    self:buildBed()
    self:buildIslet()
    self:buildBoat()
    self:buildWater()
    self.eye = graphics3d.newCamera({clear = 'environment', nearPlane = Lagoon.nearPlane, farPlane = Lagoon.reach * 2})
    self:lookFrom('shore')
    self:sail()
    self:frame({
        hint = 'The islet and the boat stand upside down in the water, whose waves bend them. Without a view of its own, the water mirrors only what the view shows, or the sky alone. The sun draws a net of light on the bed, where the boat keeps its shadow. Under water, the view fades into blue and the sky shows through a round window overhead. Stop the time to look at one moment.',
        code = Lagoon.code,
        controls = {
            ui.formField{label = 'View', ui.stepper{id = 'view', items = Lagoon.views, selected = 'shore', loop = true, onChange = function(event) self:lookFrom(event.selected) end}},
            ui.formField{label = 'The water mirrors', ui.stepper{id = 'mirror', items = Lagoon.mirrors, selected = 'planar', loop = true, onChange = function(event) self.water.reflections = event.selected end}},
            ui.toggle{id = 'caustics', text = 'Net of light on the bed', checked = true, onChange = function(event) self.water.caustics = event.checked end},
            ui.toggle{id = 'boat', text = 'Boat', checked = true, onChange = function(event) self:launch(event.checked) end},
            ui.toggle{id = 'time', text = 'Time runs', checked = true, onChange = function(event) self.world.timeScale = event.checked and 1 or 0 end},
        },
        focus = 'view',
    })
end

-- A clear day: the sky, whose light fills the shadows, and the sun over the left shoulder of the camera on the shore.
function Lagoon:light()
    self.world.environment = lighting3d.newEnvironment({sky = 'gradient', gradient = {zenithColor = '#2F6DB8', horizonColor = '#CFE4F2', groundColor = '#6E6A5C'}})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3.2, direction = m.vec3(0.45, -1, -0.55), castsShadows = true, shadowDistance = 30})
end

-- The height of the bed at a place: soft dunes of sand on the floor of the lagoon, the islet and the shore.
function Lagoon:ground(x, z)
    local islet, shore = Lagoon.islet, Lagoon.shore
    local away = (m.vec2(x, z) - islet.center):length()
    local rise = 1 - m.smoothstep(islet.flat, islet.foot, away)
    local bank = m.smoothstep(shore.from, shore.to, z)
    local dunes = self.noise:simplex(x * 0.35, 0, z * 0.35) * 0.12 * (1 - rise) * (1 - bank)
    return -Lagoon.depth + dunes + math.max(rise * (islet.top + Lagoon.depth), bank * (shore.top + Lagoon.depth))
end

-- The bed in one mesh, pale sand under the water that turns to grass over the beach.
function Lagoon:buildBed()
    local sand, grass = m.color('#FFE9D3A0'), m.color('#FF7FB24A')
    local mesh = outdoors.disc(m.vec3(0, 0, 0), Lagoon.reach, Lagoon.bedSegments, {
        height = function(x, z) return self:ground(x, z) end,
        color = function(place) return sand:lerp(grass, m.smoothstep(0.35, 0.55, place.y)) end,
    })
    self.world:add({mesh = mesh, materials = {graphics3d.newMaterial({roughness = 0.95})}})
end

-- The windmill and the sheep of its file on the grass of the islet without the square of ground that the file brings, the rocks and the crates that sank.
function Lagoon:buildIslet()
    local middle = Lagoon.islet.center
    local place = m.vec3(middle.x, Lagoon.islet.top - 0.02, middle.y)
    local mill = assets.load('models-3d/windmill.glb'):instantiate(nodes3d.tree(scene.world(self)), {position = place, rotation = m.fromAxisAngle(m.vec3(0, 1, 0), 0.5)})
    mill:find('Windmill/Ground'):destroy()
    self.sails = mill:find('Windmill/Tower/Cap/Sails')

    local rock = self:rock()
    local stone = graphics3d.newMaterial({baseColor = m.color('#FF8C8F98'), roughness = 0.9})
    for _, spot in ipairs(Lagoon.rocks) do
        local x, z, size, turn = table.unpack(spot)
        self.world:add({mesh = rock, materials = {stone}, transform = m.compose(m.vec3(x, self:ground(x, z) + size * 0.25, z), m.fromAxisAngle(m.vec3(0, 1, 0), turn), m.vec3(size, size * 0.7, size))})
    end

    local crate = Models.get('physics-3d/water', 'FloatCrate')
    local wood = Models.materials(crate, {panel = Lagoon.paint('#FFC98B4B'), frame = Lagoon.paint('#FF8A5A33')})
    for _, spot in ipairs(Lagoon.crates) do
        local x, z, turn = table.unpack(spot)
        self.world:add({mesh = crate.mesh, materials = wood, transform = m.compose(m.vec3(x, self:ground(x, z) + 0.2, z), m.fromAxisAngle(m.vec3(0.2, 1, 0.1):normalized(), turn))})
    end
end

-- A rock of one meter around, a ball whose surface the noise pushes in and out into lumps and hollows.
function Lagoon:rock()
    local ball = graphics3d.primitives.icosphere({radius = 1, subdivisions = 4})
    local positions = ball:attribute('position')
    for index, point in ipairs(positions) do
        local lump = self.noise:simplex(point.x * 1.1, point.y * 1.1, point.z * 1.1) * 0.7 + self.noise:simplex(point.x * 2.5, point.y * 2.5, point.z * 2.5) * 0.3
        positions[index] = point * (1 + 0.2 * lump)
    end
    local welded = graphics3d.meshTools.weld(graphics3d.newMeshData({positions = positions, indices = ball:indices()}))
    return graphics3d.newMesh({positions = welded:attribute('position'), indices = welded:indices(), generateNormals = math.pi})
end

-- The work boat of the tests of physics with a red hull, which the water shows upside down.
function Lagoon:buildBoat()
    local boat = Models.get('physics-3d/water', 'WorkBoat')
    local parts = {hull = Lagoon.paint('#FFD9483B'), deck = Lagoon.paint('#FFC98B4B'), rail = Lagoon.paint('#FFF2EEE6')}
    self.boat = self.world:add({mesh = boat.mesh, materials = Models.materials(boat, parts)})
end

function Lagoon.paint(color)
    return graphics3d.newMaterial({baseColor = m.color(color), roughness = 0.6})
end

-- The water with gentle waves over the whole lagoon, whose foam starts past the sharpness of their crests, so only what the boat stirs foams. The square of its wakes stays around the course of the boat, so a view from elsewhere shows the same wake.
function Lagoon:buildWater()
    self.waves = m.gerstnerWaves3d({{direction = {1, 0.3}, wavelength = 7, amplitude = 0.04, steepness = 0.2}, {direction = {-0.4, 1}, wavelength = 3.2, amplitude = 0.02}})
    self.lagoonMaterial = graphics3d.newMaterial({preset = 'water', alphaMode = 'opaque', transmission = 1, doubleSided = true})
    self.lagoonMaterial:set('water_color', {0.03, 0.4, 0.48, 1})
    self.lagoonMaterial:set('water_foam', {0.9, 0.95, 1, 0.4})
    self.lagoonMaterial:set('water_surface', {0.04, 0.12, 1.5, 0.4})
    self.lagoonMaterial:set('water_transmission', {0.85, 1.5, 9, 0})
    self.world:add({mesh = outdoors.disc(m.vec3(0, 0, 0), Lagoon.reach, Lagoon.waterSegments, {eye = Lagoon.eyes.shore.at.y}), materials = {self.lagoonMaterial}, castsShadows = false})
    self.water = self.world:addWater({material = self.lagoonMaterial, waves = self.waves, level = 0, reflections = 'planar', caustics = true, wakeArea = 24, wakeCenter = Lagoon.course.center})
end

-- Moves the camera to a view. The cells of the water grow with their distance from the middle of the lagoon, so near the camera they measure what its own distance from there gives them.
function Lagoon:lookFrom(name)
    local view = Lagoon.eyes[name]
    self.eye.position = view.at
    self.eye:lookAt(view.toward)
    local growth = 2 * math.pi / Lagoon.waterSegments
    self.lagoonMaterial:set('water_grid', {growth * m.vec2(view.at.x, view.at.z):length(), growth, 0, 0})
end

-- Puts the boat on the water or takes it out, with its wake and its dry hold.
function Lagoon:launch(sailing)
    self.sailing = sailing
    self.boat.visible = sailing
    self:sail()
end

-- Moves the boat along its circle by the time of the world, so it stands still with the waves. It rides the waves that show, leans with them, pushes the water under it and keeps it out of its hold.
function Lagoon:sail()
    if not self.sailing then
        self.water.pushers, self.water.exclusions = {}, {}
        return
    end

    local course, time = Lagoon.course, self.world.time
    local angle = time * course.speed
    local x = course.center.x + math.cos(angle) * course.radius
    local z = course.center.z - math.sin(angle) * course.radius
    local height, normal = self.waves:sample(m.vec2(x, z), time)
    local heading = m.fromAxisAngle(m.vec3(0, 1, 0), angle + math.pi / 2)
    local across = m.vec3(normal.z, 0, -normal.x)
    local lean = math.min(across:length(), 1)
    local turn = lean > 1e-5 and m.fromAxisAngle(across:normalized(), math.asin(lean)) * heading or heading
    local place = m.vec3(x, height, z)
    self.boat.transform = m.compose(place, turn)
    self.water.pushers = {{center = place, radius = 0.8, depth = 0.12}}
    self.water.exclusions = {m.obb3d(place + turn:rotate(Lagoon.hold.center), turn, Lagoon.hold.halfExtents)}
end

function Lagoon:update(dt)
    Lagoon.super.update(self, dt)
    self:sail()
    self.sails.rotation = m.fromAxisAngle(m.vec3(0, 0, 1), self.world.time * 0.9)
    self:status(self:describe())
end

-- Says why a part that the person asked for does not show on this device, or what the water does.
function Lagoon:describe()
    local support = self.water:support()
    for _, part in ipairs({'reflections', 'caustics', 'underwater', 'wake'}) do
        if support[part].reason ~= '' then
            return support[part].reason
        end
    end
    return string.format('Every part of the water runs on this device. The waves run for %.1f seconds.', self.world.time)
end

function Lagoon:render()
    outdoors.render(self, self.world, self.eye)
end

return Lagoon
