-- Picking and levels of detail: a field of rocks of three levels of detail that each draw in their own color, a beam that sweeps the field from a post and lights the rock it hits with a marker where it meets the surface, and a fog line past which the far rocks stop drawing, with the bias of the levels and the draw distance to choose.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Results = require('harness.results')
local Test = require('harness.test')

local Picking = haylen.class('Picking', Test)

local kBiases = {{id = '1', text = 'Bias 1'}, {id = '0.5', text = 'Bias 0.5, coarser sooner'}, {id = '2', text = 'Bias 2, finer longer'}}
local kDistances = {{id = 'all', text = 'Draw every rock'}, {id = '12', text = 'Draw within 12 meters'}, {id = '7', text = 'Draw within 7 meters'}}

local kCode = [[
local rock = graphics3d.meshTools.generateLods(data, {levels = 2, screenSize = 0.12})
local mesh = graphics3d.newMesh(rock, {pickable = true})
local instance = world:add({mesh = mesh, materials = {fine, middle, coarse}, maxDistance = 12, lodBias = 2})
local hit = world:raycast(m.ray3d(origin, direction), {layers = 1})
print(hit.instance.lodLevel, hit.point, hit.normal)]]

-- A rock with three levels of detail, whose levels each name a material of their own, so the colors show which level draws. A rock of the front row covers about 0.14 of the height of the view and one of the back row about 0.04, so the middle level draws below 0.12 and the coarsest below 0.06, and the field shows all three.
function Picking.rock()
    local tools = graphics3d.meshTools
    local data = graphics3d.primitives.sphere({radius = 0.35, widthSegments = 24, heightSegments = 16})
    local detailed = tools.generateLods(data, {levels = 2, ratio = 0.25, maxError = 1, screenSize = 0.12})
    local levels = {}
    for index, level in ipairs(detailed.lods) do
        levels[index] = {screenSize = level.screenSize, submeshes = {{firstIndex = level.submeshes[1].firstIndex, indexCount = level.submeshes[1].indexCount, material = index + 1}}}
    end
    return graphics3d.newMesh({positions = detailed:attribute('position'), normals = detailed:attribute('normal'), indices = detailed:indices(), submeshes = {{firstIndex = 1, indexCount = detailed.lods[1].submeshes[1].firstIndex - 1, material = 1}}, lods = levels, pickable = true})
end

function Picking:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local primitives = graphics3d.primitives
    local ground = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.33, b = 0.28, a = 1}, roughness = 0.95})
    local fine = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.7, b = 0.4, a = 1}, roughness = 0.7})
    local middle = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.75, b = 0.3, a = 1}, roughness = 0.7})
    local coarse = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.35, b = 0.3, a = 1}, roughness = 0.7})
    local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 0.4, g = 0.9, b = 1, a = 1}, emissiveStrength = 6})
    self.world:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(40, 40)})), materials = {ground}, layers = 2})
    local rock = Picking.rock()
    self.rocks = {}
    for row = 0, 7 do
        for column = -4, 4 do
            local place = m.vec3(column * 1.4 + (row % 2) * 0.7, 0.35, -row * 1.8)
            self.rocks[#self.rocks + 1] = self.world:add({mesh = rock, materials = {fine, middle, coarse}, transform = m.compose(place)})
        end
    end
    self.marker = self.world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.08})), materials = {glow}, layers = 2, visible = false})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.2, g = 0.18, b = 0.15, a = 1}, intensity = 1})
    self.world:addLight({type = 'directional', direction = m.vec3(-0.4, -1, -0.6), intensity = 3})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.2, 4), clearColor = {r = 0.62, g = 0.72, b = 0.82, a = 1}})
    self.eye:lookAt(m.vec3(0, 0, -5))
    self:frame({
        hint = 'Green rocks draw at full detail, yellow ones at the middle level and red ones at the coarsest. A bias below 1 turns the rocks coarse sooner and a bias above 1 keeps them fine longer, and a level changes only past a margin, so a rock at the edge never flickers. The beam lights the rock it hits with a marker on its surface, and the draw distance leaves out the far rocks.',
        code = kCode,
        controls = {
            ui.formField{label = 'Detail', ui.stepper{id = 'bias', items = kBiases, selected = '1', onChange = function(event) self:setBias(tonumber(event.value)) end}},
            ui.formField{label = 'Distance', ui.stepper{id = 'distance', items = kDistances, selected = 'all', onChange = function(event) self:setDistance(event.value) end}},
        },
        focus = 'bias',
    })
end

function Picking:setBias(bias)
    for _, instance in ipairs(self.rocks) do
        instance.lodBias = bias
    end
end

function Picking:setDistance(choice)
    local distance = choice == 'all' and math.huge or tonumber(choice)
    for _, instance in ipairs(self.rocks) do
        instance.maxDistance = distance
    end
end

-- Casts the beam from the post across the field and marks the first rock it meets.
function Picking:update(dt)
    Picking.super.update(self, dt)
    self.time = self.time + dt
    local angle = math.sin(self.time * 0.5) * 0.9
    local direction = m.vec3(math.sin(angle), -0.12, -math.cos(angle))
    local hit = self.world:raycast(m.ray3d(m.vec3(0, 1.2, 1.5), direction), {layers = 1})
    if self.lit then
        self.lit.tint = {r = 1, g = 1, b = 1, a = 1}
        self.lit = nil
    end
    self.marker.visible = hit ~= nil
    if hit then
        hit.instance.tint = {r = 0.3, g = 0.9, b = 1, a = 1}
        self.lit = hit.instance
        self.marker.transform = m.compose(hit.point)
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Drawn %d, coarser %d, past their distance %d', rendering.instances3D or 0, rendering.lodDraws3D or 0, rendering.distanceCulled3D or 0))
    if not self.checked and self.time > 1 then
        self.checked = true
        self:checkLevels()
    end
end

-- Checks once, with the bias of 1 that the test starts with, that the field draws rocks at each of the three levels, so a run of every test fails on levels that leave out a color that the test shows.
function Picking:checkLevels()
    local counts = {0, 0, 0}
    for _, instance in ipairs(self.rocks) do
        counts[instance.lodLevel + 1] = counts[instance.lodLevel + 1] + 1
    end
    self.results = self.results or Results(self.entry.code)
    local passed = counts[1] > 0 and counts[2] > 0 and counts[3] > 0
    self.results:set('levels', passed and 'pass' or 'fail', 'The rocks draw at each level of detail', string.format('%d rocks draw at full detail, %d at the middle level and %d at the coarsest.', counts[1], counts[2], counts[3]))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Picking:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return Picking
