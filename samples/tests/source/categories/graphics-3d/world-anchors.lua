-- World anchors: names that float over three friends who stroll around an old wall on a village green, which shrink with distance and hide or fade while the wall covers them, and the marker of a treasure that keeps to the edge of the view with an arrow while the slowly turning camera looks away from it.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')

local WorldAnchors = haylen.class('WorldAnchors', Test)

local kModes = {{id = 'fade', text = 'Fade'}, {id = 'hide', text = 'Hide'}, {id = 'none', text = 'Always show'}}

-- The friends, each with the tint of the clothes, the radius of the circle in meters, its speed in radians per second and where on it the walk starts.
local kWalkers = {
    {name = 'Ada', tint = m.color('#FFFFB8A0'), radius = 3.4, speed = 0.4, phase = 0.9},
    {name = 'Bo', tint = m.color('#FFA8D4FF'), radius = 4.6, speed = -0.28, phase = 2.1},
    {name = 'Cy', tint = m.color('#FFFFE890'), radius = 5.8, speed = 0.21, phase = 4.6},
}
-- The clip of the walk takes this many meters for each second of its time, and a name rests this far over the feet.
local kStride = 1.75
local kNameHeight = 1.95

-- The village around the green: each model with its place, its turn and its size, and the oaks with theirs.
local kBuildings = {
    {file = 'models-3d/cottage.glb', at = m.vec3(-8.5, 0, -9), turn = 0.6, size = 2.3},
    {file = 'models-3d/cottage.glb', at = m.vec3(8, 0, -10), turn = -0.55, size = 2.3},
    {file = 'models-3d/windmill.glb', at = m.vec3(-0.5, 0, -17), turn = 0.15, size = 2.6},
    {file = 'models-3d/cottage.glb', at = m.vec3(17, 0, -1), turn = -1.4, size = 2.3},
}
local kOaks = {{-14, -3, 1.1, 0.3}, {3.6, -13.5, 0.9, 1.7}, {13, -15, 1.3, 2.9}, {-5, -21, 1.2, 4.1}, {-17, -15, 1.4, 5}, {22, -10, 1.2, 0.9}, {-13, 7, 1, 2.2}, {8.5, -20, 1.3, 3.4}}
-- The flat green reaches this far from its middle, where the land rises into hills, and the path that the friends wear into the grass lies between these radii.
local kGreen, kReach, kHill = 24, 220, 16
local kPath = {from = 2.7, to = 6.6}

-- The treasure stands beside the green, out of the view while the camera looks the other way.
local kObjective = m.vec3(-9, 0, 5.4)

local kCode = [[
local anchor = graphics3d.newAnchor(camera, walker, {offset = m.vec3(0, 1.95, 0), occlusion = 'fade', scaleDistance = 8, minScale = 0.5})
local tag = ui.mount(ui.panel{padding = 8, ui.label{text = 'Ada'}}, {owner = self})
tag:anchorTo(anchor)
local goal = graphics3d.newAnchor(camera, m.vec3(-9, 1.5, 5.4), {clampToScreen = true})
ui.mount(ui.panel{padding = 8, ui.label{text = 'Treasure'}}, {owner = self}):anchorTo(goal)]]

function WorldAnchors:enter()
    self.time = 0
    self.mode = 'fade'
    self.world = graphics3d.renderWorld(scene.world(self))
    self.tree = nodes3d.tree(scene.world(self))
    self.noise = m.noise2d(9)
    self:light()
    self:buildLand()
    self:buildWall()
    self:buildTreasure()
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.3, 11), clear = 'environment', fieldOfView = math.rad(50), farPlane = 500, exposure = 1, post = {toneMapping = 'neutral'}, effects = {'ambientOcclusion'}})
    self:look()
    self:addWalkers()

    self.goal = graphics3d.newAnchor(self.eye, kObjective + m.vec3(0, 1.5, 0), {clampToScreen = true})
    self.goalGui = ui.mount(ui.panel{padding = 8, ui.label{text = 'Treasure'}}, {owner = self})
    self.goalGui:anchorTo(self.goal)

    self:frame({
        hint = 'The names follow the friends and shrink as they walk away, fade or hide while the wall covers them, and the marker of the treasure keeps to the edge of the view with an arrow toward it while the camera looks away.',
        code = kCode,
        controls = {
            ui.formField{label = 'Behind the wall', ui.stepper{id = 'mode', items = kModes, selected = 'fade', onChange = function(event) self:choose(event.selected) end}},
        },
        focus = 'mode',
    })
end

-- A clear afternoon: the sky, whose light fills the shadows, and the sun over the left shoulder of the camera.
function WorldAnchors:light()
    self.world.environment = lighting3d.newEnvironment({sky = 'gradient', gradient = {zenithColor = '#3E86D8', horizonColor = '#D4ECF8', groundColor = '#7C8A54'}})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.84, a = 1}, intensity = 3.2, direction = m.vec3(0.5, -1, -0.6), castsShadows = true, shadowCascades = 3, shadowDistance = 60})
end

-- The land in one mesh: a flat green with the path that the friends wear into it, and hills around it.
function WorldAnchors:buildLand()
    -- The colors of the points of a mesh are in linear light.
    local light, dark, earth = m.colorSpace.decode(m.color('#FF86C24E'), 'srgb'), m.colorSpace.decode(m.color('#FF5F9E3A'), 'srgb'), m.colorSpace.decode(m.color('#FFD2A968'), 'srgb')
    local mesh = outdoors.disc(m.vec3(0, 0, 0), kReach, 128, {
        height = function(x, z)
            local rise = m.smoothstep(kGreen, kReach * 0.6, m.vec2(x, z):length())
            return rise * kHill * (1 + 0.6 * self.noise:fractal(x / 50, z / 50, {octaves = 3}))
        end,
        color = function(place)
            local away = m.vec2(place.x, place.z):length() + self.noise:fractal(place.x, place.z, {octaves = 2}) * 0.35
            local worn = m.smoothstep(kPath.from, kPath.from + 0.5, away) * (1 - m.smoothstep(kPath.to - 0.5, kPath.to, away))
            return dark:lerp(light, 0.5 + self.noise:fractal(place.x / 7, place.z / 7, {octaves = 2})):lerp(earth, worn)
        end,
    })
    self.world:add({mesh = mesh, materials = {graphics3d.newMaterial({roughness = 0.95})}})

    for _, building in ipairs(kBuildings) do
        local root = assets.load(building.file):instantiate(self.tree, {position = building.at, rotation = m.fromAxisAngle(m.up(), building.turn), scale = m.vec3(building.size, building.size, building.size)})
        self.sails = self.sails or root:find('Windmill/Tower/Cap/Sails')
    end
    for _, oak in ipairs(kOaks) do
        local x, z, size, turn = table.unpack(oak)
        assets.load('graphics-3d/oak.glb'):instantiate(self.tree, {position = m.vec3(x, -0.05, z), rotation = m.fromAxisAngle(m.up(), turn), scale = m.vec3(size, size, size)})
    end
end

-- The wall is what is left of an old one: rows of rounded blocks of stone taller than the friends, so it hides each of them whole as they pass behind it, with a few blocks gone from its top.
function WorldAnchors:buildWall()
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.09, segments = 4}))
    local random = m.random(5)
    local stones = {}
    for index, color in ipairs({'#FFD9D0BF', '#FFC9BEAA', '#FFE4DCCB'}) do
        stones[index] = graphics3d.newMaterial({baseColor = m.color(color), roughness = 0.85})
    end
    for row = 0, 4 do
        for column = 0, 4 do
            if row < 4 or column == 0 or column == 3 then
                local x = -2 + column + (row % 2) * 0.24 - 0.12
                local size = m.vec3(0.97, 0.5, 0.62 + random:range(-0.05, 0.05))
                self.world:add({mesh = block, materials = {stones[random:integer(1, #stones)]}, transform = m.compose({x, 0.24 + row * 0.51, random:range(-0.03, 0.03)}, m.fromAxisAngle(m.up(), random:range(-0.03, 0.03)), size)})
            end
        end
    end
end

-- The treasure is a chest under a golden beacon that turns.
function WorldAnchors:buildTreasure()
    assets.load('models-3d/chest.glb'):instantiate(self.tree, {position = kObjective, rotation = m.fromAxisAngle(m.up(), 1)})
    local gold = graphics3d.newMaterial({baseColor = m.color('#FFFFC93C'), metallic = 1, roughness = 0.3})
    self.beacon = self.world:add({mesh = graphics3d.newMesh(graphics3d.primitives.octahedron({radius = 0.28})), materials = {gold}})
end

-- Each friend is the character of the tests of animation in clothes of another tint, with a name anchored over the head.
function WorldAnchors:addWalkers()
    local model = assets.load('animation-3d/buddy.glb')
    self.walkers = {}
    for _, walker in ipairs(kWalkers) do
        local root = model:instantiate(self.tree)
        graphics3d.setMesh(root:find('Body'):component('mesh3d'), model.meshes[1], {graphics3d.newMaterial({baseColor = walker.tint, roughness = 0.6})})
        local animator = animation3d.animator(root:component('animator3d'))
        animator.clip = 'walk'
        animator.speed = math.abs(walker.speed) * walker.radius / kStride
        local anchor = graphics3d.newAnchor(self.eye, root, {offset = m.vec3(0, kNameHeight, 0), occlusion = 'fade', scaleDistance = 8, minScale = 0.5})
        local tag = ui.mount(ui.panel{padding = 8, ui.label{text = walker.name}}, {owner = self})
        tag:anchorTo(anchor)
        local entry = {walker = walker, root = root, anchor = anchor}
        self:place(entry)
        table.insert(self.walkers, entry)
    end
end

function WorldAnchors:choose(mode)
    self.mode = mode
    for _, entry in ipairs(self.walkers) do
        entry.anchor.occlusion = mode
    end
end

-- Stands a friend on the circle around the wall, with the face along the way.
function WorldAnchors:place(entry)
    local walker = entry.walker
    local angle = walker.phase + self.time * walker.speed
    local forward = walker.speed > 0 and 1 or -1
    entry.root.position = m.vec3(math.cos(angle) * walker.radius, 0, math.sin(angle) * walker.radius)
    entry.root.rotation = m.fromAxisAngle(m.up(), math.atan(-math.sin(angle) * forward, math.cos(angle) * forward))
end

-- The camera swings from side to side, so the treasure leaves the view and comes back.
function WorldAnchors:look()
    local swing = math.sin(self.time * 0.2) * 0.9
    self.eye:lookAt(m.vec3(math.sin(swing) * 11, 1.3, 11 - math.cos(swing) * 11))
end

function WorldAnchors:update(dt)
    WorldAnchors.super.update(self, dt)
    self.time = self.time + dt
    for _, entry in ipairs(self.walkers) do
        self:place(entry)
    end
    self.sails.rotation = m.fromAxisAngle(m.vec3(0, 0, 1), self.time * 0.5)
    self.beacon.transform = m.compose(kObjective + m.vec3(0, 1.05 + math.sin(self.time * 2) * 0.05, 0), m.fromAxisAngle(m.up(), self.time))
    self:look()
    self:count()
end

-- The view measures how much of a friend it sees only while its name fades or hides, and a friend outside the view is out of sight.
function WorldAnchors:count()
    if self.mode == 'none' then
        self:status('Names always show, so the view measures none of them')
        return
    end

    local seen = 0
    for _, entry in ipairs(self.walkers) do
        if entry.anchor.visibility >= 0.5 then
            seen = seen + 1
        end
    end
    self:status(string.format('Friends in sight %d of %d', seen, #self.walkers))
end

function WorldAnchors:render()
    outdoors.render(self, self.world, self.eye)
end

return WorldAnchors
