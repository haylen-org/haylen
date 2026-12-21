-- Material textures: a panel of square tiles on a wall, whose normal texture raises each tile with a bevel, whose metallic and roughness texture makes the tiles polished metal and the grout rough stone, whose occlusion texture darkens the grout under the sky and whose emissive texture lights a strip in each tile. The person drags the lamp in front of the panel or taps the panel to hold the lamp there, turns each texture on and off, and sets how far the normals tilt and how bright the strips glow. The code card shows the calls with the values on screen.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local MaterialTextures = haylen.class('MaterialTextures', Stage3D)

MaterialTextures.yaw = math.rad(-22)
MaterialTextures.pitch = math.rad(12)

-- The side of the textures in pixels, the tiles along each side, and the share of a tile that its bevel takes.
MaterialTextures.size = 128
MaterialTextures.tiles = 4
MaterialTextures.bevel = 0.18

-- The middle of the panel, the side of the panel in meters, and how far in front of the panel a tap holds the lamp.
MaterialTextures.center = m.vec3(0, 1.7, 0.08)
MaterialTextures.side = 3
MaterialTextures.lampReach = 0.9

-- The textures the toggles turn on and off, each with the property of the material it fills and the texture it fills it with.
MaterialTextures.slots = {
    {id = 'normal', text = 'Normal texture', property = 'normalTexture', texture = 'bumps'},
    {id = 'surface', text = 'Metallic and roughness texture', property = 'metallicRoughnessTexture', texture = 'surface'},
    {id = 'occlusion', text = 'Occlusion texture', property = 'occlusionTexture', texture = 'surface'},
    {id = 'glow', text = 'Emissive texture', property = 'emissiveTexture', texture = 'glow'},
}

MaterialTextures.code = [[
panel.normalTexture = bumps
panel.normalScale = 1.00
panel.metallicRoughnessTexture = surface
panel.occlusionTexture = surface
panel.emissiveTexture = glow
panel.emissiveStrength = 1.50]]

-- Where a pixel lies in its tile, from 0 to 1 on each axis.
function MaterialTextures.tileCoordinates(x, y)
    local u = (x + 0.5) / MaterialTextures.size * MaterialTextures.tiles % 1
    local v = (y + 0.5) / MaterialTextures.size * MaterialTextures.tiles % 1
    return u, v
end

-- Paints the four images of the panel pixel by pixel: the color, the occlusion in red with the roughness in green and the metallic in blue, the normal and the glow.
function MaterialTextures.paint()
    local size = MaterialTextures.size
    local color = graphics.newImage(size, size, {r = 0, g = 0, b = 0, a = 1})
    local surface = graphics.newImage(size, size, {r = 0, g = 0, b = 0, a = 1})
    local bumps = graphics.newImage(size, size, {r = 0.5, g = 0.5, b = 1, a = 1})
    local glow = graphics.newImage(size, size, {r = 0, g = 0, b = 0, a = 1})
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u, v = MaterialTextures.tileCoordinates(x, y)
            local edge = math.min(u, v, 1 - u, 1 - v)
            local grout = edge < 0.04
            if grout then
                color:setPixel(x, y, {r = 0.32, g = 0.3, b = 0.28, a = 1})
                surface:setPixel(x, y, {r = 0.35, g = 0.95, b = 0, a = 1})
            else
                color:setPixel(x, y, {r = 0.78, g = 0.74, b = 0.66, a = 1})
                surface:setPixel(x, y, {r = 1, g = 0.3, b = 1, a = 1})
            end
            -- The bevel tilts the normal toward the nearest edge of the tile.
            if not grout and edge < MaterialTextures.bevel then
                local nx, ny = 0, 0
                if edge == u then
                    nx = -1
                elseif edge == 1 - u then
                    nx = 1
                elseif edge == v then
                    ny = 1
                else
                    ny = -1
                end
                local tilt = 0.6
                bumps:setPixel(x, y, {r = 0.5 + nx * tilt * 0.5, g = 0.5 + ny * tilt * 0.5, b = 0.9, a = 1})
            end
            if not grout and math.abs(v - 0.5) < 0.06 and u > 0.3 and u < 0.7 then
                glow:setPixel(x, y, {r = 0.3, g = 0.85, b = 1, a = 1})
            end
        end
    end
    return {
        color = graphics.newTexture(color, {filter = 'linear'}),
        surface = graphics.newTexture(surface, {filter = 'linear', colorSpace = 'linear'}),
        bumps = graphics.newTexture(bumps, {filter = 'linear', colorSpace = 'linear'}),
        glow = graphics.newTexture(glow, {filter = 'linear'}),
    }
end

-- A square panel that faces along positive `z`, with texture coordinates and its tangents.
function MaterialTextures.makePanel()
    local half = MaterialTextures.side / 2
    local normal = m.vec3(0, 0, 1)
    return graphics3d.newMesh({
        positions = {m.vec3(-half, -half, 0), m.vec3(half, -half, 0), m.vec3(half, half, 0), m.vec3(-half, half, 0)},
        normals = {normal, normal, normal, normal},
        uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
        indices = {1, 2, 3, 1, 3, 4},
        generateTangents = true,
    })
end

function MaterialTextures:enter()
    local center = MaterialTextures.center
    self:look({bounds = m.box3d({-1.8, 0, -0.2}, {1.8, center.y * 2, 0.6}), yaw = MaterialTextures.yaw, pitch = MaterialTextures.pitch})
    self:ground({size = m.vec2(6, 4.5), center = m.vec2(0, 0.8)})
    local world = self:renderWorld()
    local rig = self:rig()
    self.textures = MaterialTextures.paint()
    self.enabled = {normal = true, surface = true, occlusion = true, glow = true}
    self.glow = 1.5
    self.panel = graphics3d.newMaterial({baseColorTexture = self.textures.color, emissiveColor = {r = 1, g = 1, b = 1, a = 1}})
    self:apply()
    -- The panel hangs on the front of a wall of plain stone, which the camera sees from behind too.
    local wall = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.01, segments = 2}))
    world:add({mesh = wall, materials = {self:material('scenery')}, transform = m.compose({0, center.y, 0}, nil, {MaterialTextures.side + 0.4, center.y * 2, 0.14})})
    world:add({mesh = MaterialTextures.makePanel(), materials = {self.panel}, transform = m.compose(center)})
    -- The sun shines low and dim, so the lamp shows the bevels and the strips glow.
    rig.sun.intensity = 1.6
    rig.sun.shadowCascades = 2
    rig.sun.shadowDistance = 12
    self.lamp = world:addLight({type = 'point', color = {r = 1, g = 0.85, b = 0.7, a = 1}, intensity = 10, range = 6, position = m.vec3(1, 2.3, 1.2)})
    self:addHandle({id = 'lamp', text = 'Lamp', plane = 'wall', box = m.box3d({-2.5, 0.3, 0.4}, {2.5, 3.6, 2.5}), color = '#FFFF9E52', get = function() return self.lamp.position end, set = function(point) self.lamp.position = point end})

    local toggles = {}
    for _, slot in ipairs(MaterialTextures.slots) do
        toggles[#toggles + 1] = ui.toggle{id = slot.id, text = slot.text, checked = true, onChange = function(event)
            self.enabled[slot.id] = event.checked
            self:apply()
        end}
    end
    toggles[#toggles + 1] = ui.formField{label = 'Normal scale', ui.slider{id = 'normalScale', min = 0, max = 2, value = 1, showValue = true, onChange = function(event) self.panel.normalScale = event.value end}}
    toggles[#toggles + 1] = ui.formField{label = 'Glow', ui.slider{id = 'glowStrength', min = 0, max = 6, value = self.glow, showValue = true, onChange = function(event)
        self.glow = event.value
        self:apply()
    end}}
    self:frame({
        hint = 'The bevels of the tiles catch the lamp on the side that faces it, the polished tiles mirror it while the grout stays matte, the grout darkens where the sky reaches it less, and the strips glow whatever lights them.',
        act = 'Hold the lamp in front of a point of the panel',
        controls = toggles,
    })
end

-- Sets the textures that are on and takes away those that are off. Without its texture the emissive color would light the whole panel, so the glow goes out with it.
function MaterialTextures:apply()
    for _, slot in ipairs(MaterialTextures.slots) do
        self.panel[slot.property] = self.enabled[slot.id] and self.textures[slot.texture] or nil
    end
    self.panel.emissiveStrength = self.enabled.glow and self.glow or 0
end

-- A tap or the action button holds the lamp a little in front of the point of the panel that it meets.
function MaterialTextures:act(ray)
    local center, half = MaterialTextures.center, MaterialTextures.side / 2
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 0, 1), center))
    if hit and math.abs(hit.point.x - center.x) <= half and math.abs(hit.point.y - center.y) <= half then
        self.lamp.position = hit.point + m.vec3(0, 0, MaterialTextures.lampReach)
    end
end

-- The card follows the textures, the scale of the normals, the glow and the lamp on screen, written again only when a value it shows changes.
function MaterialTextures:showCode()
    local lines = {}
    for _, slot in ipairs(MaterialTextures.slots) do
        lines[#lines + 1] = string.format('panel.%s = %s', slot.property, self.enabled[slot.id] and slot.texture or 'nil')
        if slot.id == 'normal' then
            lines[#lines + 1] = string.format('panel.normalScale = %.2f', self.panel.normalScale)
        end
    end
    lines[#lines + 1] = string.format('panel.emissiveStrength = %.2f', self.panel.emissiveStrength)
    local lamp = self.lamp.position
    lines[#lines + 1] = string.format('lamp.position = m.vec3(%.2f, %.2f, %.2f)', lamp.x, lamp.y, lamp.z)
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function MaterialTextures:update(dt)
    MaterialTextures.super.update(self, dt)
    self:showCode()
    local count = 0
    for _, enabled in pairs(self.enabled) do
        count = count + (enabled and 1 or 0)
    end
    self:status(string.format('Textures on %d of 4, normal scale %.2f, glow %.2f', count, self.panel.normalScale, self.panel.emissiveStrength))
end

return MaterialTextures
