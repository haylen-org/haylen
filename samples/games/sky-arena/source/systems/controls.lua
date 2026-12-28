-- Turns the device in the hands of the player into the command of a step. The stick, the keys and the remote name the direction that the plane flies to, and a mouse names a place that it flies to.
local input = require('haylen.input')
local m = require('haylen.math')

local Command = require('rules.command')
local Guns = require('rules.guns')
local Plane = require('rules.plane')
local preferences = require('systems.preferences')

local Controls = {helpRange = 760, helpAngle = 0.13}
Controls.__index = Controls

function Controls.new()
    return setmetatable({mouse = false}, Controls)
end

function Controls:read(match, camera)
    local x, y = input.vector('move')
    local mouseX, mouseY = input.mousePosition()
    if input.lastDevice() ~= 'keyboardMouse' or x ~= 0 or y ~= 0 then
        self.mouse = false
    elseif self.mouseX and (math.abs(mouseX - self.mouseX) > 2 or math.abs(mouseY - self.mouseY) > 2) then
        self.mouse = true
    end
    self.mouseX, self.mouseY = mouseX, mouseY

    local plane = match.world.planes[match.slot]
    if self.mouse and camera then
        local placeX, placeY = camera:screenToWorld(mouseX, mouseY)
        x, y = placeX - plane.x, placeY - plane.y
        if x * x + y * y < 3600 then
            x, y = 0, 0
        end
    end
    local fire = input.down('fire') or (preferences.get('help') and Controls.sees(match.world, plane))
    return Command.pack(x, y, fire, input.down('boost'))
end

-- Tells whether a plane flies right ahead of the guns, where a shot would meet it. With the help of the settings, the guns then fire by themselves.
function Controls.sees(world, plane)
    for slot, other in pairs(world.planes) do
        if slot ~= plane.slot and other.fallen == 0 and other.safe == 0 then
            local x, y = other.x - plane.x, other.y - plane.y
            local distance = math.sqrt(x * x + y * y)
            if distance < Controls.helpRange then
                local time = distance / (Guns.speed + plane.speed)
                local angle = m.atan2(y + m.sin(other.angle) * other.speed * time, x + m.cos(other.angle) * other.speed * time)
                if math.abs(Plane.wrap(angle - plane.angle)) < Controls.helpAngle + 40 / math.max(distance, 60) then
                    return true
                end
            end
        end
    end
    return false
end

return Controls
