-- Shadow atlas: a hundred spot lights that hang in a grid over the plinth of the stage at night cast the shadows of the blocks under them from tiles of one atlas, whose sides follow how much of the screen each light covers, and which the atlas keeps while nothing changes, with a block that bobs or every spot that sways, and the tiles that the frame drew and kept.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local ShadowAtlas = haylen.class('ShadowAtlas', Stage3D)

-- The lights on each side of the grid, the room between two of them and the height they hang at, in meters.
ShadowAtlas.grid = 10
ShadowAtlas.spacing = 1.6
ShadowAtlas.height = 2.4

-- The length of the cord that each lamp hangs from, in meters.
ShadowAtlas.cord = 0.4

ShadowAtlas.motions = {{id = 'still', text = 'Still'}, {id = 'block', text = 'One block bobs'}, {id = 'spots', text = 'Every spot sways'}}

-- The warm, white and cool lights that the grid takes in turn.
ShadowAtlas.colors = {{r = 1, g = 0.78, b = 0.55, a = 1}, {r = 1, g = 0.97, b = 0.92, a = 1}, {r = 0.62, g = 0.8, b = 1, a = 1}}

-- The faint sky of the night, which leaves the light of the spots to show their shadows.
ShadowAtlas.skyIntensity = 0.12

ShadowAtlas.bounds = m.box3d({-7.6, 0, -7.6}, {7.6, 2.9, 7.6})
ShadowAtlas.yaw = math.rad(-20)
ShadowAtlas.pitch = math.rad(30)

ShadowAtlas.code = [[
for index = 0, 99 do
    local position = m.vec3(index % 10 * 1.6, 2.4, math.floor(index / 10) * 1.6)
    world:addLight({type = 'spot', intensity = 12, range = 3, position = position,
        outerConeAngle = 0.6, castsShadows = true})
end
local kept = debug.stats().rendering.shadowTilesCached3D]]

function ShadowAtlas:enter()
    self.time = 0
    self.motion = 'still'
    self:look({bounds = ShadowAtlas.bounds, yaw = ShadowAtlas.yaw, pitch = ShadowAtlas.pitch})
    self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    rig.sun.visible = false
    rig.sky.intensity = ShadowAtlas.skyIntensity
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.3, 0.6, 0.3), radius = 0.03, segments = 3}))
    local lamp = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.11, height = 0.1, radialSegments = 20}))
    local cord = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.012, bottomRadius = 0.012, height = ShadowAtlas.cord, radialSegments = 8}))
    local glow = self:material('accent', {emissive = 40})
    self.blocks = {}
    self.spots = {}
    self.lamps = {}
    self.cords = {}
    for row = 1, ShadowAtlas.grid do
        for column = 1, ShadowAtlas.grid do
            local x, z = ShadowAtlas.spotPlace(column, row)
            local index = #self.spots + 1
            local color = ShadowAtlas.colors[(row + column) % 3 + 1]
            self.cords[index] = world:add({mesh = cord, materials = {self:material('rubber')}, castsShadows = false})
            self.blocks[index] = world:add({mesh = block, materials = {self:material('body')}, transform = m.compose({x + 0.25, 0.3, z})})
            self.lamps[index] = world:add({mesh = lamp, materials = {glow}, castsShadows = false})
            self.spots[index] = world:addLight({type = 'spot', color = color, intensity = 12, range = 3, position = m.vec3(x, ShadowAtlas.height, z), direction = m.vec3(0, -1, 0), innerConeAngle = 0.3, outerConeAngle = 0.6, castsShadows = true})
        end
    end
    self:place()
    -- The labels stand beside the whole grid, each at the height of the light it names at the right corner of the nearest row and of the farthest one, so their leaders stay short.
    self:label({text = 'Near spots draw large tiles', at = self.spots[100].position, around = ShadowAtlas.bounds})
    self:label({text = 'Far spots draw small tiles', at = self.spots[10].position, around = ShadowAtlas.bounds})
    self:frame({
        hint = 'Each block casts the shadow of the spot above it, the shadows of the near spots hold more detail than the far ones, and while nothing moves the frame keeps every tile and draws none.',
        controls = {
            ui.formField{label = 'Motion', ui.stepper{id = 'motion', items = ShadowAtlas.motions, selected = 'still', wrap = true, onChange = function(event) self:setMotion(event.selected) end}},
        },
    })
end

-- The place on the plinth of the light of the column and the row of the grid.
function ShadowAtlas.spotPlace(column, row)
    local middle = (ShadowAtlas.grid + 1) / 2
    return (column - middle) * ShadowAtlas.spacing, (row - middle) * ShadowAtlas.spacing
end

-- A change of motion puts the block and the spots back where they stand still.
function ShadowAtlas:setMotion(value)
    self.motion = value
    self.time = 0
    self:place()
end

-- Bobs the first block and sways the spots with their lamps for the motion.
function ShadowAtlas:place()
    local x, z = ShadowAtlas.spotPlace(1, 1)
    local lift = self.motion == 'block' and math.sin(self.time * 3) * 0.3 or 0
    self.blocks[1].transform = m.compose({x + 0.25, 0.3 + lift, z})
    local sway = self.motion == 'spots' and math.sin(self.time * 2) * 0.3 or 0
    for index, spot in ipairs(self.spots) do
        local column, row = (index - 1) % ShadowAtlas.grid + 1, (index - 1) // ShadowAtlas.grid + 1
        local spotX, spotZ = ShadowAtlas.spotPlace(column, row)
        local position = m.vec3(spotX + sway, ShadowAtlas.height, spotZ)
        spot.position = position
        self.lamps[index].transform = m.compose(position + m.vec3(0, 0.05, 0))
        self.cords[index].transform = m.compose(position + m.vec3(0, 0.1 + ShadowAtlas.cord / 2, 0))
    end
end

function ShadowAtlas:update(dt)
    ShadowAtlas.super.update(self, dt)
    if self.motion ~= 'still' then
        self.time = self.time + dt
        self:place()
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Spots %d, shadow tiles drawn %d, kept %d', #self.spots, rendering.shadowTiles3D or 0, rendering.shadowTilesCached3D or 0))
end

return ShadowAtlas
