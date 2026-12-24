-- The crowns of the trees and the parasols of the beach, which thin out while they stand between the camera and the player, so none of them hides the mechanic or the car.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')

local Crowns = haylen.class('Crowns')

-- The node of the model of each kind, the height of the middle of its crown over its foot and the reach of the crown around it, in meters.
Crowns.shapes = {
    cypress = {node = 'Cypress', middle = 2.6, reach = 1.8},
    oak = {node = 'Oak', middle = 3.5, reach = 2.1},
    palm = {node = 'Palm', middle = 4.7, reach = 1.9},
    parasol = {node = 'Parasol', middle = 2.1, reach = 1.5},
}

-- The share of a crown that stays while it stands in the way, and how fast it thins out and comes back.
Crowns.least = 0.2
Crowns.speed = 9

-- The meters around the player within which a crown can stand in the way, and the seconds between two picks of them.
Crowns.reach = 16
Crowns.pick = 0.4

function Crowns:init(districts)
    self.districts = districts
    self.near = {}
    self.wait = 0
    for kind in pairs(Crowns.shapes) do
        for _, material in ipairs(assets.load('models/props/' .. kind .. '.glb').materials) do
            material.alphaMode = 'hashed'
        end
    end
    districts:on('unloading', function(_, parts) self:restore(parts.crowns) end)
end

-- The crowns of a district, from its nodes, whose names start with their kind.
function Crowns.gather(nodes)
    local crowns = {}
    for _, node in ipairs(nodes) do
        local shape = Crowns.shapes[node.name:match('^%a+')]
        if shape then
            local mesh = node:find(shape.node):component('mesh3d')
            crowns[#crowns + 1] = {mesh = mesh, middle = node.worldPosition + m.vec3(0, shape.middle, 0), reach = shape.reach, share = mesh:get('tint').a}
        end
    end
    return crowns
end

-- Makes crowns whole at once, such as those of a district that leaves.
function Crowns:restore(crowns)
    for _, crown in ipairs(crowns) do
        self:show(crown, 1)
        self.near[crown] = nil
    end
end

-- Makes every crown whole, for the views over the roofs.
function Crowns:restoreAll()
    for _, parts in pairs(self.districts.parts) do
        self:restore(parts.crowns)
    end
    self.wait = 0
end

-- Thins out the crowns between the eye and the player.
function Crowns:update(dt, eye, player)
    self.wait = self.wait - dt
    if self.wait <= 0 then
        self.wait = Crowns.pick
        self:pickNear(player)
    end
    local sight = m.segment3d(eye, player)
    for crown in pairs(self.near) do
        local hides = sight:closestPoint(crown.middle):distance(crown.middle) < crown.reach
        self:show(crown, m.lerp(crown.share, hides and Crowns.least or 1, m.dampFactor(Crowns.speed, dt)))
    end
end

-- Picks the crowns around the player and keeps those that still come back.
function Crowns:pickNear(player)
    for crown in pairs(self.near) do
        if crown.share > 0.99 then
            self:show(crown, 1)
            self.near[crown] = nil
        end
    end
    for _, parts in pairs(self.districts.parts) do
        for _, crown in ipairs(parts.crowns) do
            if crown.middle:distance(player) < Crowns.reach then
                self.near[crown] = true
            end
        end
    end
end

function Crowns:show(crown, share)
    if share ~= crown.share then
        crown.share = share
        crown.mesh:set('tint', {r = 1, g = 1, b = 1, a = share})
    end
end

return Crowns
