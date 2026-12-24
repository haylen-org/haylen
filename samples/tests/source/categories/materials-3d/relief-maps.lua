-- Relief maps: a corner of a courtyard at dusk, whose floor of cobbles is one flat panel that its height map raises stone by stone, whose wall is another flat panel where a bump map carves a rosette, with a leather pouf whose grain comes from two detail maps, and a light map that holds the glow of the lantern with the soft shadow of the pouf and the light of the sky in the corner, which the test bakes as it starts. The person turns each kind of map on and off, drags the sun, which moves the light over the relief, and sets how deep the cobbles reach and how strong the grain is. The code card shows the maps with the values on screen.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local ReliefMaps = haylen.class('ReliefMaps', Stage3D)

ReliefMaps.yaw = math.rad(-16)
ReliefMaps.pitch = math.rad(24)
ReliefMaps.bounds = m.box3d({-1.8, 0, -1.2}, {1.8, 2.1, 1.35})

-- The panels of the floor and of the wall: the corner where their maps start, and their two sides in meters.
ReliefMaps.floorPanel = {corner = m.vec3(-1.7, 0.06, -1.1), across = m.vec3(3.4, 0, 0), down = m.vec3(0, 0, 2.4)}
ReliefMaps.wallPanel = {corner = m.vec3(-1.7, 1.9, -1.1), across = m.vec3(3.4, 0, 0), down = m.vec3(0, -1.9, 0)}

-- The meters that one repeat of the cobbles covers, and the square of the wall that the rosette fills, from its left edge and its top edge.
ReliefMaps.cobbleSpan = 1.3
ReliefMaps.rosette = {left = 1.45, top = 0.25, side = 1.1}

-- The height that the carving of the rosette spans in meters, and the repeats of the grain over each side of the pouf.
ReliefMaps.carvingHeight = 0.045
ReliefMaps.grainRepeats = 3

-- The pouf, by its middle and half of its size, and the lantern that hangs from the wall.
ReliefMaps.poufAt = m.vec3(0.62, 0.31, 0.1)
ReliefMaps.poufHalf = m.vec3(0.36, 0.25, 0.36)
ReliefMaps.lanternAt = m.vec3(-1, 1.12, -0.62)

-- The layers of the map texture that all three materials share.
ReliefMaps.layers = {cobbles = 1, rosette = 2, grainColor = 3, grainNormal = 4, floorLight = 5, wallLight = 6}

-- The baked light: the texels of each panel, the light of the lantern in candela in linear light, half the side of its flame, whose corners shine, the light of the sky at dusk as the radiance that reaches an open floor, and the brightest light that the light map holds.
ReliefMaps.texels = {columns = 40, rows = 26}
ReliefMaps.lanternLight = {3.2, 1.85, 0.85}
ReliefMaps.flameHalf = 0.05
ReliefMaps.skyLight = {0.2, 0.23, 0.32}
ReliefMaps.lightRange = 8

-- The sun hangs low at the left, so it grazes the wall and the floor.
ReliefMaps.center = m.vec3(0, 0.6, 0)
ReliefMaps.sunReach = 2.4
ReliefMaps.sunStart = m.vec3(0.75, -0.6, -0.45)

ReliefMaps.code = [[
local maps = graphics3d.newMapTexture({cobbleHeights, rosetteHeights, grainColors, grainNormals, floorLight, wallLight})
local floor = graphics3d.newMaterial({baseColorTexture = cobbles, mapTexture = maps})
floor.heightMap = {layer = 1}
floor.bumpMap = {layer = 1}
floor.lightMap = {layer = 5, texCoord = 1}]]

function ReliefMaps:enter()
    self:look({bounds = ReliefMaps.bounds, yaw = ReliefMaps.yaw, pitch = ReliefMaps.pitch})
    self:ground({size = m.vec2(4.6, 3.6), center = m.vec2(0, 0.05)})
    self.enabled = {height = true, bump = true, detail = true, light = true}
    self.depth = 0.045
    self:addMaterials()
    self:addPanels()
    self:addLantern()
    self:addLabels()
    self:apply()

    -- The sun is as dim as at dusk, and the light of the sky reaches the pouf, and the panels only while their light map is off.
    local rig = self:rig()
    self.sun = rig.sun
    self.sun.color = {r = 1, g = 0.88, b = 0.76, a = 1}
    self.sun.intensity = 2
    self.sun.shadowCascades = 1
    self.sun.shadowDistance = 10
    rig.sky.intensity = 1
    self:moveSun(ReliefMaps.center - ReliefMaps.sunStart:normalized() * ReliefMaps.sunReach)
    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = ReliefMaps.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})

    self:frame({
        hint = 'Look along the floor and turn the height map off: the stones no longer hide the mortar behind them, and only the bumps still catch the sun. Turn the light map off and the glow of the lantern goes with the shadow of the pouf in it, since nothing but the map holds them.',
        controls = {
            self:toggle('height', 'Height map of the cobbles'),
            self:toggle('bump', 'Bump maps of the cobbles and the rosette'),
            self:toggle('detail', 'Detail maps of the leather'),
            self:toggle('light', 'Light map of the floor and the wall'),
            ui.formField{label = 'Depth of the cobbles', ui.slider{id = 'depth', min = 0, max = 0.08, step = 0.005, value = self.depth, showValue = true, decimals = 3, onChange = function(event)
                self.depth = event.value
                self:apply()
            end}},
            ui.formField{label = 'Strength of the grain', ui.slider{id = 'grain', min = 0, max = 2, step = 0.05, value = 1, showValue = true, onChange = function(event) self.leather.detailNormalScale = event.value end}},
        },
    })
end

-- The switch of one kind of map.
function ReliefMaps:toggle(kind, text)
    return ui.toggle{id = kind, text = text, checked = true, onChange = function(event)
        self.enabled[kind] = event.checked
        self:apply()
    end}
end

-- The three materials read their maps from one map texture, whose last two layers the test bakes.
function ReliefMaps:addMaterials()
    local maps = graphics3d.newMapTexture({
        assets.load('materials-3d/cobbles-height.png', 'image'),
        assets.load('materials-3d/rosette-height.png', 'image'),
        assets.load('materials-3d/leather-color.png', 'image'),
        assets.load('materials-3d/leather-normal.png', 'image'),
        ReliefMaps.bake(ReliefMaps.floorPanel, m.up(), ReliefMaps.floorSky),
        ReliefMaps.bake(ReliefMaps.wallPanel, m.vec3(0, 0, 1), ReliefMaps.wallSky),
    })
    local cobbles = assets.texture('materials-3d/cobbles.png', {filter = 'linear', wrap = 'repeat', mipmaps = true})
    self.floor = graphics3d.newMaterial({baseColorTexture = cobbles, roughness = 0.8, mapTexture = maps, lightMapRange = ReliefMaps.lightRange})
    self.wall = graphics3d.newMaterial({baseColor = '#FFD9C6A6', roughness = 0.85, mapTexture = maps, bumpScale = ReliefMaps.carvingHeight, lightMapRange = ReliefMaps.lightRange})
    self.leather = graphics3d.newMaterial({baseColor = '#FF9A4F2C', roughness = 0.5, mapTexture = maps})
end

-- A flat panel of two triangles, whose first texture coordinates count the meters along its sides over the `span` and whose second ones cover it once, for its light map.
function ReliefMaps.panelMesh(panel, normal, span)
    local corner, across, down = panel.corner, panel.across, panel.down
    local wide, tall = across:length() / span, down:length() / span
    return graphics3d.newMesh({
        positions = {corner, corner + across, corner + across + down, corner + down},
        normals = {normal, normal, normal, normal},
        uv0 = {m.vec2(0, 0), m.vec2(wide, 0), m.vec2(wide, tall), m.vec2(0, tall)},
        uv1 = {m.vec2(0, 0), m.vec2(1, 0), m.vec2(1, 1), m.vec2(0, 1)},
        indices = {1, 4, 3, 1, 3, 2},
    })
end

-- The floor and the wall, each a panel in front of a slab of stone that gives it its thickness and its shadow, and the pouf.
function ReliefMaps:addPanels()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    world:add({mesh = ReliefMaps.panelMesh(ReliefMaps.floorPanel, m.up(), ReliefMaps.cobbleSpan), materials = {self.floor}, castsShadows = false})
    world:add({mesh = ReliefMaps.panelMesh(ReliefMaps.wallPanel, m.vec3(0, 0, 1), 1), materials = {self.wall}, castsShadows = false})
    local slab = graphics3d.newMesh(primitives.box({size = m.vec3(3.4, 0.056, 2.4)}))
    world:add({mesh = slab, materials = {self:material('stone')}, transform = m.compose({0, 0.028, 0.1})})
    local back = graphics3d.newMesh(primitives.box({size = m.vec3(3.4, 1.9, 0.12)}))
    world:add({mesh = back, materials = {self:material('stone')}, transform = m.compose({0, 0.95, -1.164})})
    local pouf = graphics3d.newMesh(primitives.roundedBox({size = ReliefMaps.poufHalf * 2, radius = 0.12, segments = 12}))
    world:add({mesh = pouf, materials = {self.leather}, transform = m.compose(ReliefMaps.poufAt)})
end

-- The lantern glows in its own color and lights nothing by itself, since its light is baked. It hangs from an arm of the wall.
function ReliefMaps:addLantern()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local at = ReliefMaps.lanternAt
    local iron = self:material('rubber')
    local rod = graphics3d.newMesh(primitives.cylinder({topRadius = 0.014, bottomRadius = 0.014, height = 1, radialSegments = 16}))
    local lid = graphics3d.newMesh(primitives.cylinder({topRadius = 0.03, bottomRadius = 0.1, height = 0.07, radialSegments = 32}))
    local base = graphics3d.newMesh(primitives.cylinder({topRadius = 0.075, bottomRadius = 0.075, height = 0.025, radialSegments = 32}))
    local glass = graphics3d.newMesh(primitives.cylinder({topRadius = 0.07, bottomRadius = 0.055, height = 0.17, radialSegments = 32}))
    world:add({mesh = rod, materials = {iron}, transform = m.compose({at.x, at.y + 0.33, at.z - 0.24}, m.fromAxisAngle(m.right(), m.halfPi), {1, 0.48, 1})})
    world:add({mesh = rod, materials = {iron}, transform = m.compose({at.x, at.y + 0.23, at.z}, nil, {1, 0.22, 1})})
    world:add({mesh = lid, materials = {iron}, transform = m.compose(at + m.vec3(0, 0.12, 0))})
    world:add({mesh = base, materials = {iron}, transform = m.compose(at - m.vec3(0, 0.097, 0))})
    world:add({mesh = glass, materials = {self:material('accent', {emissive = 5})}, transform = m.compose(at), castsShadows = false})
end

function ReliefMaps:addLabels()
    local rosette = ReliefMaps.rosette
    local pouf = m.box3d(ReliefMaps.poufAt - ReliefMaps.poufHalf, ReliefMaps.poufAt + ReliefMaps.poufHalf)
    self.labels = {
        height = {text = 'Height map', label = self:label({text = 'Height map', at = m.vec3(-0.75, 0.06, 0.9), side = 'below'})},
        bump = {text = 'Bump map', label = self:label({text = 'Bump map', at = m.vec3(-1.7 + rosette.left + rosette.side / 2, 1.9 - rosette.top, -1.1), side = 'above'})},
        detail = {text = 'Detail maps', label = self:label({text = 'Detail maps', at = ReliefMaps.poufAt, around = pouf, side = 'right'})},
        light = {text = 'Light map', label = self:label({text = 'Light map', at = m.vec3(-1.45, 0.95, -1.1), side = 'left'})},
    }
end

-- The light of the sky on the floor: the wall hides half of the sky at its foot, and the pouf hides the floor right beside it.
function ReliefMaps.floorSky(point)
    local away = point.z - ReliefMaps.wallPanel.corner.z
    local height = ReliefMaps.wallPanel.corner.y
    local open = 0.5 + 0.5 * away / math.sqrt(away * away + height * height)
    local beside = math.max(math.abs(point.x - ReliefMaps.poufAt.x) - ReliefMaps.poufHalf.x, 0)
    local before = math.max(math.abs(point.z - ReliefMaps.poufAt.z) - ReliefMaps.poufHalf.z, 0)
    return open * (1 - 0.65 * math.exp(-math.sqrt(beside * beside + before * before) / 0.14))
end

-- The light of the sky on the wall, which sees half of the sky and less of it near the floor.
function ReliefMaps.wallSky(point)
    return 0.7 - 0.3 * math.exp(-point.y / 0.35)
end

-- Bakes the light of a panel into an image: at the middle of each texel, the light of the corners of the flame that the pouf does not hide, over pi, as a light map holds it, and the share `sky` of the light of the sky.
function ReliefMaps.bake(panel, normal, sky)
    local columns, rows = ReliefMaps.texels.columns, ReliefMaps.texels.rows
    local pouf = m.box3d(ReliefMaps.poufAt - ReliefMaps.poufHalf, ReliefMaps.poufAt + ReliefMaps.poufHalf)
    local half = ReliefMaps.flameHalf
    local corners = {}
    for corner = 0, 7 do
        local x, y, z = corner % 2 * 2 - 1, corner // 2 % 2 * 2 - 1, corner // 4 * 2 - 1
        corners[#corners + 1] = ReliefMaps.lanternAt + m.vec3(x, y, z) * half
    end

    local light = collections.newFloatBuffer(columns * rows * 4, 1)
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            local point = panel.corner + panel.across * ((column + 0.5) / columns) + panel.down * ((row + 0.5) / rows)
            local lit = 0
            for _, corner in ipairs(corners) do
                local toward = corner - point
                local distance = toward:length()
                if not m.ray3d(point, toward, distance):cast(pouf) then
                    lit = lit + math.max(toward:dot(normal), 0) / (distance * distance * distance)
                end
            end
            lit = lit / #corners / math.pi
            local open = sky(point)
            local index = (row * columns + column) * 4
            for channel = 1, 3 do
                light[index + channel] = ReliefMaps.lanternLight[channel] * lit + ReliefMaps.skyLight[channel] * open
            end
        end
    end
    return graphics3d.meshTools.encodeLightmap({width = columns, height = rows, light = light}, ReliefMaps.lightRange)
end

-- The sun shines from its handle toward the middle of the scene.
function ReliefMaps:moveSun(point)
    self.sunPoint = point
    self.sun.direction = (ReliefMaps.center - point):normalized()
end

-- Gives the materials the maps that are on and takes away the others, whose labels are struck out. The bumps of the cobbles rise as many meters as their relief reaches, so the light follows the depth.
function ReliefMaps:apply()
    local on, layers, rosette = self.enabled, ReliefMaps.layers, ReliefMaps.rosette
    local grain = m.vec2(ReliefMaps.grainRepeats, ReliefMaps.grainRepeats)
    self.floor.heightMap = on.height and {layer = layers.cobbles} or nil
    self.floor.heightScale = self.depth
    self.floor.bumpMap = on.bump and {layer = layers.cobbles} or nil
    self.floor.bumpScale = self.depth * ReliefMaps.cobbleSpan
    self.floor.lightMap = on.light and {layer = layers.floorLight, texCoord = 1} or nil
    self.wall.bumpMap = on.bump and {layer = layers.rosette, scale = m.vec2(1 / rosette.side, 1 / rosette.side), offset = m.vec2(-rosette.left / rosette.side, -rosette.top / rosette.side), wrapU = 'clamp', wrapV = 'clamp'} or nil
    self.wall.lightMap = on.light and {layer = layers.wallLight, texCoord = 1} or nil
    self.leather.detailColorMap = on.detail and {layer = layers.grainColor, scale = grain} or nil
    self.leather.detailNormalMap = on.detail and {layer = layers.grainNormal, scale = grain} or nil
    for kind, entry in pairs(self.labels) do
        Stage3D.setLabel(entry.label, on[kind] and entry.text or string.format('[s]%s[/s]', entry.text))
    end
end

-- The card follows the maps that are on and their values, written again only when one of them changes.
function ReliefMaps:showCode()
    local on = self.enabled
    local grain = string.format('scale = m.vec2(%d, %d)', ReliefMaps.grainRepeats, ReliefMaps.grainRepeats)
    local source = table.concat({
        'floor.heightMap = ' .. (on.height and '{layer = 1}' or 'nil'),
        string.format('floor.heightScale = %.3f', self.depth),
        'floor.bumpMap = ' .. (on.bump and '{layer = 1}' or 'nil'),
        string.format('floor.bumpScale = %.3f', self.floor.bumpScale),
        'floor.lightMap = ' .. (on.light and '{layer = 5, texCoord = 1}' or 'nil'),
        'leather.detailColorMap = ' .. (on.detail and '{layer = 3, ' .. grain .. '}' or 'nil'),
        'leather.detailNormalMap = ' .. (on.detail and '{layer = 4, ' .. grain .. '}' or 'nil'),
        string.format('leather.detailNormalScale = %.2f', self.leather.detailNormalScale),
    }, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ReliefMaps:update(dt)
    ReliefMaps.super.update(self, dt)
    self:showCode()
    local count = 0
    for _, enabled in pairs(self.enabled) do
        count = count + (enabled and 1 or 0)
    end
    self:status(string.format('%d of 4 kinds of maps on, cobbles %.1f cm deep, grain %.2f', count, self.depth * ReliefMaps.cobbleSpan * 100, self.leather.detailNormalScale))
end

return ReliefMaps
