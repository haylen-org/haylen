-- The offers of the tests of the extension points of the 3D renderer: values that the test offers to every camera under names of its own through a function of "haylen.graphics3d", such as "addEffect", each with the connection that pauses or withdraws it, and that leave with the test.
local haylen = require('haylen')

local RenderOffers = haylen.class('RenderOffers')

-- Takes the function of "haylen.graphics3d" that offers a value, such as "graphics3d.addEffect", the owner that the offers end with, and the list of the offers, each with its `name` and its `value`, which it offers at once.
function RenderOffers:init(offerFunction, owner, entries)
    self.offerFunction = offerFunction
    self.owner = owner
    self.values = {}
    self.connections = {}
    for _, entry in ipairs(entries) do
        self.values[entry.name] = entry.value
        self:offer(entry.name)
    end
end

-- Offers the value of the name again, unpaused, once it was withdrawn.
function RenderOffers:offer(name)
    self.connections[name] = self.offerFunction(name, self.values[name], {owner = self.owner})
end

-- Withdraws the value of the name, so no camera may name it any longer.
function RenderOffers:withdraw(name)
    self.connections[name]:disconnect()
end

function RenderOffers:isOffered(name)
    return self.connections[name].connected
end

-- A paused offer stays offered, and the views of the cameras that name it skip it.
function RenderOffers:setPaused(name, paused)
    self.connections[name].blocked = paused
end

function RenderOffers:isPaused(name)
    return self.connections[name].blocked
end

-- The names of the list that are still offered, in their order, so a camera never names a value that nobody offers.
function RenderOffers:keepOffered(names)
    local kept = {}
    for _, name in ipairs(names) do
        if self.connections[name] == nil or self.connections[name].connected then
            kept[#kept + 1] = name
        end
    end
    return kept
end

-- A short word for the state of the offer of the name.
function RenderOffers:describe(name)
    if not self:isOffered(name) then
        return 'withdrawn'
    end
    return self:isPaused(name) and 'paused' or 'offered'
end

return RenderOffers
