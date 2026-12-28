-- Where the island stands in the room of the person. It follows the gaze over the tables that the runtime finds until the person puts it down, and an anchor then keeps it there. Where the runtime sees no surfaces, the island stands in front of the person at the height of a table.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Placement = haylen.class('Placement')

-- How far in front of the person the island stands without a surface, in meters.
Placement.ahead = 0.95

-- The invisible sheet that shows only the shadow of the island on the table, its side in meters and how dark the shadow is.
Placement.shadow = {size = 1.8, strength = 0.5}

function Placement:init(world)
    local shadow = graphics3d.newMaterial({model = 'shadowOnly', alphaMode = 'blend', baseColor = m.color(0, 0, 0, Placement.shadow.strength)})
    local size = Placement.shadow.size
    self.sheet = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(size, size)})), materials = {shadow}, transform = m.compose({0, config.stand.table, 0}), visible = false})
    self.isActive = false
end

function Placement:begin(session)
    self.session = session
    self.isActive = true
    self.sheet.visible = true
    if self.anchor then
        self.anchor:remove()
        self.anchor = nil
    end
    if not self.aim and self:has('hitTest') then
        self.aim = session:addHitTest()
    end
    self.pose = nil
end

function Placement:has(feature)
    for _, name in ipairs(self.session.features) do
        if name == feature then
            return true
        end
    end
    return false
end

-- Whether the runtime finds the surfaces of the room.
function Placement:seesSurfaces()
    return self.aim ~= nil or #self.session.planes > 0
end

-- The place in the space of the session where the island would stand now: where the gaze meets a surface, the nearest table that the runtime knows, or a place in front of the person.
function Placement:look()
    local viewer = self.session.viewer
    local ahead = viewer.orientation:rotate(m.forward())
    local yaw = math.atan(-ahead.x, -ahead.z)
    local hit = self.aim and self.aim.hits[1]
    if hit then
        return {position = hit.position, yaw = yaw}
    end
    for _, plane in ipairs(self.session.planes) do
        if plane.label == 'table' then
            return {position = plane.position, yaw = yaw}
        end
    end
    local flat = m.vec3(ahead.x, 0, ahead.z):normalized()
    local place = viewer.position + flat * Placement.ahead
    return {position = m.vec3(place.x, config.stand.table - config.stand.floor, place.z), yaw = yaw}
end

-- Fixes the island where it shows.
function Placement:put()
    self.isActive = false
    self.anchor = self.session:addAnchor({position = self.pose.position, orientation = m.fromAxisAngle(m.up(), self.pose.yaw)})
end

-- Moves the rig so the table of the world lies where the island stands in the room.
function Placement:update(rig)
    if self.isActive then
        if self:seesSurfaces() or not self.pose then
            self.pose = self:look()
        end
    elseif self.anchor and self.anchor.tracked then
        local ahead = self.anchor.orientation:rotate(m.forward())
        self.pose = {position = self.anchor.position, yaw = math.atan(-ahead.x, -ahead.z)}
    end
    rig.heightOffset = 0
    rig.yaw = -self.pose.yaw
    rig.position = m.vec3(0, config.stand.table, 0) - m.fromAxisAngle(m.up(), -self.pose.yaw):rotate(self.pose.position)
end

function Placement:finish()
    self.isActive = false
    self.sheet.visible = false
    self.anchor, self.aim, self.pose = nil, nil, nil
end

return Placement
