-- Hides the small corrections of a match: a rider that moves to its right place glides there in a moment instead of jumping.
local Smoothing = {reach = 130, share = 0.86}
Smoothing.__index = Smoothing

function Smoothing.new()
    return setmetatable({offsets = {}}, Smoothing)
end

-- Notes that the rider in a slot moved from where the screen shows it. A longer way, such as a fall, shows at once.
function Smoothing:note(slot, x, y, rider)
    local offset = self.offsets[slot] or {x = 0, y = 0}
    offset.x, offset.y = offset.x + x - rider.x, offset.y + y - rider.y
    if offset.x * offset.x + offset.y * offset.y > Smoothing.reach * Smoothing.reach then
        offset.x, offset.y = 0, 0
    end
    self.offsets[slot] = offset
end

function Smoothing:update(dt)
    local share = Smoothing.share ^ (dt * 60)
    for _, offset in pairs(self.offsets) do
        offset.x, offset.y = offset.x * share, offset.y * share
    end
end

return Smoothing
