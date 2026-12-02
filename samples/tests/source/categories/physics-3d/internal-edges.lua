-- Crates that slide over a flat floor made of a mesh of many triangles: on the left they catch on the edges between the triangles and hop, on the right `enhancedInternalEdgeRemoval` leaves out the contacts with those edges, so they slide smoothly.
local haylen = require('haylen')
local physics3d = require('haylen.physics3d')

local SideView = require('categories.physics-3d.side-view')

local InternalEdges = haylen.class('InternalEdges3D', SideView)

InternalEdges.code = [[
local floor = physics3d.newMesh(positions, indices)  -- A flat floor of many triangles.
-- Bodies slide over the edges between the triangles without catching on them.
local world = physics3d.newWorld({enhancedInternalEdgeRemoval = true})
world:addBody({type = 'static', shape = floor})
world:addBody({shape = physics3d.newBox({0.4, 0.4, 0.4}), linearVelocity = {6, 0, 0}})]]

-- The floor is a grid of cells of a quarter of a meter, two triangles each.
InternalEdges.cells = 36
InternalEdges.cell = 0.25

function InternalEdges:enter()
    self:frame{
        code = InternalEdges.code,
        hint = 'Every two seconds both sides launch a crate along a flat floor of many triangles. The status shows the highest hop of each side, which on the right stays near zero.',
    }
    local positions, indices = {}, {}
    local count, cell = InternalEdges.cells, InternalEdges.cell
    for row = 0, 4 do
        for column = 0, count do
            positions[#positions + 1] = {column * cell - count * cell / 2, 0, row * cell - 0.5}
        end
    end
    for row = 0, 3 do
        for column = 0, count - 1 do
            local first = row * (count + 1) + column + 1
            local below = first + count + 1
            for _, index in ipairs({first, below, first + 1, first + 1, below, below + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    local floor = physics3d.newMesh(positions, indices)
    self.halves = {}
    for index, removal in ipairs({false, true}) do
        local world = physics3d.newWorld({owner = self, enhancedInternalEdgeRemoval = removal})
        local ground = world:addBody({type = 'static', shape = floor})
        self.halves[index] = {world = world, ground = ground, crates = {}, highest = 0, offset = (index - 1.5) * 2 * SideView.halfOffset}
    end
    self.clock = 2
end

function InternalEdges:launch()
    for _, half in ipairs(self.halves) do
        for _, crate in ipairs(half.crates) do
            crate:destroy()
        end
        half.crates = {half.world:addBody({shape = physics3d.newBox({0.4, 0.4, 0.4}), position = {-4, 0.2, 0}, linearVelocity = {3.5, 0, 0}, friction = 0.05})}
    end
end

function InternalEdges:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= 2 then
        self.clock = 0
        self:launch()
    end
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        for _, crate in ipairs(half.crates) do
            half.highest = math.max(half.highest, crate.y - 0.2)
        end
    end
end

function InternalEdges:update(dt)
    InternalEdges.super.update(self, dt)
    self:status(string.format('Highest hop without removal: %.1f cm. With removal: %.1f cm.', self.halves[1].highest * 100, self.halves[2].highest * 100))
end

function InternalEdges:draw()
    self:compare('Edges inside the mesh', 'Enhanced internal edge removal', -320)
    for _, half in ipairs(self.halves) do
        self:ground(half.offset, 0, InternalEdges.cells * InternalEdges.cell)
        self:drawBodies(half.crates, half.offset)
    end
end

return InternalEdges
