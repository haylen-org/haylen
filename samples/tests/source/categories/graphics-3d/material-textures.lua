-- Material textures: a panel of square tiles whose normal texture raises each tile with a bevel, whose metallic and roughness texture makes the tiles polished metal and the grout rough stone, whose occlusion texture darkens the grout under the sky and whose emissive texture lights a strip in each tile, under a lamp that circles the panel, with each texture on or off.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local MaterialTextures = haylen.class('MaterialTextures', Test)

-- The side of the textures in pixels, the tiles along each side, and the share of a tile that its bevel takes.
local kSize = 128
local kTiles = 4
local kBevel = 0.18

local kCode = [[
local bumps = graphics.newTexture(normals, {colorSpace = 'linear'})
local panel = graphics3d.newMaterial({
    baseColorTexture = color, metallicRoughnessTexture = surface,
    occlusionTexture = surface, normalTexture = bumps,
    emissiveTexture = glow, emissiveColor = {r = 1, g = 1, b = 1, a = 1},
})]]

-- Where a pixel lies in its tile, from 0 to 1 on each axis.
function MaterialTextures.tileCoordinates(x, y)
    local u = (x + 0.5) / kSize * kTiles % 1
    local v = (y + 0.5) / kSize * kTiles % 1
    return u, v
end

-- Paints the five images of the panel pixel by pixel: the color, the metallic and roughness with the occlusion in red, the normal and the glow.
function MaterialTextures.paint()
    local color = graphics.newImage(kSize, kSize, {r = 0, g = 0, b = 0, a = 1})
    local surface = graphics.newImage(kSize, kSize, {r = 0, g = 0, b = 0, a = 1})
    local bumps = graphics.newImage(kSize, kSize, {r = 0.5, g = 0.5, b = 1, a = 1})
    local glow = graphics.newImage(kSize, kSize, {r = 0, g = 0, b = 0, a = 1})
    for y = 0, kSize - 1 do
        for x = 0, kSize - 1 do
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
            if not grout and edge < kBevel then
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

-- A square panel of 3 meters that faces the camera, with texture coordinates and its tangents.
function MaterialTextures.makePanel()
    local normal = m.vec3(0, 0, 1)
    return graphics3d.newMesh({
        positions = {m.vec3(-1.5, -1.5, 0), m.vec3(1.5, -1.5, 0), m.vec3(1.5, 1.5, 0), m.vec3(-1.5, 1.5, 0)},
        normals = {normal, normal, normal, normal},
        uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
        indices = {1, 2, 3, 1, 3, 4},
        generateTangents = true,
    })
end

function MaterialTextures:enter()
    self.time = 0
    self.textures = MaterialTextures.paint()
    self.material = graphics3d.newMaterial({emissiveColor = {r = 1, g = 1, b = 1, a = 1}, emissiveStrength = 1.5})
    self.enabled = {normal = true, surface = true, glow = true}
    self:apply()
    self.world = graphics3d.newRenderWorld()
    self.world:add({mesh = MaterialTextures.makePanel(), materials = {self.material}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.25, g = 0.22, b = 0.2, a = 1}, intensity = 0.6})
    self.lamp = self.world:addLight({type = 'point', color = {r = 1, g = 0.85, b = 0.7, a = 1}, intensity = 6, range = 8})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 0, 4.2), clearColor = Test.stageColor})
    self:place()
    self:frame({
        hint = 'The lamp circles the panel: the bevels of the tiles catch its light on the side that faces it, the polished tiles shine while the grout stays matte, and the strips glow in the dark.',
        code = kCode,
        controls = {
            ui.toggle{id = 'normal', text = 'Normal texture', checked = true, onChange = function(event) self:toggle('normal', event.checked) end},
            ui.toggle{id = 'surface', text = 'Metallic, roughness and occlusion', checked = true, onChange = function(event) self:toggle('surface', event.checked) end},
            ui.toggle{id = 'glow', text = 'Emissive texture', checked = true, onChange = function(event) self:toggle('glow', event.checked) end},
        },
        focus = 'normal',
    })
end

function MaterialTextures:toggle(name, enabled)
    self.enabled[name] = enabled
    self:apply()
end

-- Sets the textures that are on, and takes away those that are off.
function MaterialTextures:apply()
    local material, textures, enabled = self.material, self.textures, self.enabled
    material.baseColorTexture = textures.color
    material.normalTexture = enabled.normal and textures.bumps or nil
    material.metallicRoughnessTexture = enabled.surface and textures.surface or nil
    material.occlusionTexture = enabled.surface and textures.surface or nil
    material.emissiveTexture = enabled.glow and textures.glow or nil
    material.emissiveStrength = enabled.glow and 1.5 or 0
end

function MaterialTextures:place()
    local time = self.time
    self.lamp.position = m.vec3(math.cos(time) * 1.6, math.sin(time) * 1.6, 1)
end

function MaterialTextures:update(dt)
    MaterialTextures.super.update(self, dt)
    self.time = self.time + dt
    self:place()
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function MaterialTextures:render()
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

return MaterialTextures
