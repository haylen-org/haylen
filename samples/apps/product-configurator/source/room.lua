-- The room of the person: the chair in a session of augmented reality, which a runtime of the platform or of a plugin runs where the device sees the world around it, such as a phone. A ring lies where a ray from the middle of the view meets the floor, the person places the chair there on an anchor that turns it to face them, and the chair stays there with a soft shadow under it while they walk around it, lit by the light of the room where the runtime estimates it and hidden behind what stands in front of it where the runtime measures the depth of the room.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local Chair = require('chair')
local Style = require('style')

local Room = haylen.class('Room')

-- The features that the session uses where the runtime has them, besides the hit tests that it needs.
Room.features = {'anchors', 'planeDetection', 'lightEstimation', 'depthSensing', 'cameraAccess'}

-- The exposure that shows a white surface white under 500 lux, the light of a bright room, and the glow of the ring that shows it in the color of the accent under that exposure.
Room.exposure = math.pi / 500
Room.glow = 500 / math.pi

-- The light where the runtime estimates none: a sky over the floor and a key from above the person, in lux.
Room.restingSky = 220
Room.restingKey = 280
Room.restingDirection = m.vec3(0.3, -0.85, -0.4)

-- The side of the soft shadow under the chair in meters, and the pixels across its texture.
Room.shadowSize = 1.3
Room.shadowTexels = 64

-- What the hint says while the ring looks for the floor, once it lies on the floor and once the chair stands there.
Room.hints = {
    searching = 'Move slowly around the room until the ring lies on the floor.',
    found = 'Place the chair where the ring lies on the floor.',
    placed = 'The chair stands in your room. Walk around it, or move it to the ring.',
}

Room.reticleMesh = graphics3d.primitives.ring({innerRadius = 0.09, outerRadius = 0.12, thetaSegments = 64})
Room.shadowMesh = graphics3d.primitives.plane({size = m.vec2(1, 1)})

-- Shows the chair in the room through the running `session`, with its GUI and its world, which end with the GUI once the session ended, under the `owner`, the scene of the app.
function Room:init(session, owner)
    self.session = session
    self.gui = ui.mount(self:frame(), {owner = owner, placement = 'screen'})
    self.gui:command('done', 'focus')
    local world = nodes.newWorld({owner = self.gui})
    self.world = graphics3d.renderWorld(world)
    self.sky = self.world:addLight({type = 'hemisphere', color = m.color('#FFF4F1EC'), groundColor = m.color('#FFD8CDBE'), intensity = Room.restingSky})
    self.key = self.world:addLight({type = 'directional', color = m.color('#FFFFF6EA'), intensity = Room.restingKey, direction = Room.restingDirection})
    self.chair = Chair(world)
    self.chair:setShown(false)
    local shadowMaterial = graphics3d.newMaterial({model = 'unlit', baseColor = m.color(0, 0, 0, 1), baseColorTexture = Room.shadowTexture(), alphaMode = 'blend', depthWrite = 'never'})
    self.shadow = self.world:add({mesh = graphics3d.newMesh(Room.shadowMesh), materials = {shadowMaterial}, castsShadows = false, visible = false})
    local clay = m.color(Style.color.clay)
    local ring = graphics3d.newMaterial({baseColor = clay, emissiveColor = clay, emissiveStrength = Room.glow, roughness = 0.6})
    self.reticle = self.world:add({mesh = graphics3d.newMesh(Room.reticleMesh), materials = {ring}, castsShadows = false, visible = false})
    self.camera = graphics3d.newCamera({exposure = Room.exposure, nearPlane = 0.05, farPlane = 50, post = {toneMapping = 'none'}})
    self.hint = 'searching'
    self.canPlace = false
end

function Room:frame()
    local space = Style.space
    return ui.stack{id = 'room', align = 'stretch', onCancel = function() self:leave() end,
        ui.card{anchor = 'stretchTop', margin = {space.s, space.s, 0, space.s}, padding = {space.m, space.l},
            ui.label{id = 'hint', text = Room.hints.searching},
        },
        ui.row{anchor = 'stretchBottom', margin = {0, space.s, space.l, space.s}, gap = space.s, justify = 'center',
            ui.button{id = 'done', text = 'Done', onClick = function() self:leave() end},
            ui.button{id = 'place', text = 'Place the chair', variant = 'primary', enabled = false, onClick = function() self:place() end},
        },
    }
end

-- The texture of the shadow: black whose alpha fades from the middle to nothing at the edge.
function Room.shadowTexture()
    local size = Room.shadowTexels
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u = (x + 0.5) / size * 2 - 1
            local v = (y + 0.5) / size * 2 - 1
            local fade = math.max(0, 1 - math.sqrt(u * u + v * v))
            bytes[#bytes + 1] = string.char(0, 0, 0, math.floor(fade * fade * 140 + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

-- The nearest hit of the ray from the middle of the view on a level surface, such as the floor, or nil.
function Room:floorHit()
    local hit = self.aim and self.aim.hits[1]
    if hit and hit.orientation:rotate(m.up()).y > 0.9 then
        return hit
    end
    return nil
end

-- Places the chair on an anchor where the ring lies, turned to face the person, in place of where it stood before.
function Room:place()
    local hit = self:floorHit()
    local view = self.session.views[1]
    if not hit or not view then
        return
    end
    if self.anchor then
        self.anchor:remove()
    end
    local toPerson = view.position - hit.position
    local facing = m.fromAxisAngle(m.up(), math.atan(toPerson.x, toPerson.z))
    self.anchor = self.session:addAnchor({position = hit.position, orientation = facing, owner = self.gui})
    self.chair:setShown(true)
    self.shadow.visible = true
    self.gui:set('place', {text = 'Move the chair here'})
end

-- Closes the session, which ends the room once its runtime stopped it.
function Room:leave()
    local state = self.session.state
    if state ~= 'stopping' and state ~= 'ended' then
        self.session:close()
    end
end

function Room:isOver()
    return self.session.state == 'ended'
end

function Room:close()
    self.gui:close()
end

-- The ray from the middle of the view starts once the session runs, the ring lies on the floor that it meets, the chair and its shadow stand on their anchor and the key shines as the strongest light of the room.
function Room:update()
    if not self.aim and self.session.running then
        self.aim = self.session:addHitTest({owner = self.gui})
    end
    local hit = self:floorHit()
    self.reticle.visible = hit ~= nil
    if hit then
        self.reticle.transform = m.compose(hit.position + m.vec3(0, 0.006, 0), hit.orientation)
    end
    self:allowPlacing(hit ~= nil)

    local anchor = self.anchor
    if anchor then
        self.chair:moveTo(anchor.position, anchor.orientation)
        self.shadow.transform = m.compose(anchor.position + m.vec3(0, 0.004, 0), anchor.orientation, {Room.shadowSize, 1, Room.shadowSize})
    end
    self:showHint(anchor and 'placed' or (hit and 'found' or 'searching'))

    local light = self.session.light
    self.sky.visible = light == nil
    if light and light.mainIntensity > 0 then
        self.key.direction = light.mainDirection
        self.key.intensity = light.mainIntensity
        self.key.color = light.mainColor
    end
end

-- The button that places the chair works while the ring lies on the floor, and takes the focus the first time it does, so the accept of a gamepad or a remote places the chair.
function Room:allowPlacing(allowed)
    if allowed == self.canPlace then
        return
    end
    self.canPlace = allowed
    self.gui:set('place', {enabled = allowed})
    if allowed and not self.offered then
        self.offered = true
        self.gui:command('place', 'focus')
    end
end

function Room:showHint(hint)
    if hint == self.hint then
        return
    end
    self.hint = hint
    self.gui:set('hint', {text = Room.hints[hint]})
end

function Room:render()
    graphics3d.renderSession(self.world, self.session, self.camera)
end

return Room
