-- The scenery of the physics tests, painted in the style of the project: a day sky with drifting clouds, misty mountains and green hills behind the stage, a grassy ground strip whose surface is where bodies rest, terrain of any outline with grass along its top, water, and a starry sky for the tests in space. Every layer reaches the edges of what the camera shows, so a stage never shows the void around it at any size of the play area.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local Scenery = {}

Scenery.dirt = '#FF80401E'
Scenery.skyTop = '#FF63BDEB'
Scenery.skyBottom = '#FFD4F1FB'

-- The ground strip draws at this many world units per pixel of its image, with its grass surface this many pixels below its top.
Scenery.groundScale = 0.6
Scenery.groundSurface = 54
-- The clear rows above and under each band of the ground strip, as many as the smaller copies of a band blend together when the camera shows it at a sixteenth of its size.
Scenery.bandPadding = 16

-- The painted surfaces that fill shapes of any outline and repeat in world space, at `scale` world units for each pixel of their image.
Scenery.surfaces = {
    soil = {path = 'physics-2d/soil.png', scale = 0.7},
    rock = {path = 'physics-2d/rock.png', scale = 0.8},
}

-- The clouds of the strip one by one, by the area of each in its image, placed above the ground in a pattern that repeats every period.
Scenery.cloudPeriod = 2600
Scenery.clouds = {
    {source = {92, 95, 214, 139}, x = 0, y = -620, top = 30, scale = 1.1},
    {source = {742, 124, 153, 103}, x = 700, y = -700, top = 14, scale = 0.85},
    {source = {467, 71, 263, 172}, x = 1250, y = -650, top = 24, scale = 1.05},
    {source = {320, 119, 135, 98}, x = 2000, y = -560, top = 50, scale = 0.8},
}

local textures = {}

-- Loads a painted image once. The images drawn whole clamp at their edges, since their smaller copies would otherwise blend the opposite edge into a line along each side, and only the surfaces that repeat across a shape take `wrap = 'repeat'`.
function Scenery.texture(name, path, wrap)
    if not textures[name] then
        textures[name] = assets.texture(path, {filter = 'linear', wrap = wrap or 'clamp'})
    end
    return textures[name]
end

function Scenery.gradient(name, stops)
    if not textures[name] then
        local image = graphics.newImage(4, 256)
        image:fillGradient({angle = math.pi / 2, stops = stops})
        textures[name] = graphics.newTexture(image, {filter = 'linear'})
    end
    return textures[name]
end

-- A band of rows of the ground strip, which strokes along terrain of any outline: the grass at its top or the layers of dirt under it. The band takes `Scenery.bandPadding` clear rows above and under it, because a stroke samples its texture up to its edges, where the texture repeats across the band. So neither edge takes the color of the other edge, even in the smaller copies that a far camera samples.
function Scenery.band(name, top, height)
    if not textures[name] then
        local padding = Scenery.bandPadding
        local image = graphics.newImage(1076, height + padding * 2)
        image:blit(assets.load('camera-2d/ground.png', 'image'), 0, padding, {source = {0, top, 1076, height}})
        image:bleed()
        textures[name] = graphics.newTexture(image, {filter = 'linear', wrap = 'repeat'})
    end
    return textures[name]
end

local area = {0, 0, 0, 0}
local fillOrder = {layer = 0}
local cloudOptions = {source = {0, 0, 0, 0}, width = 0, height = 0, pivotX = 0, pivotY = 0, color = '#F2FFFFFF', layer = 0}
local options = {width = 0, height = 0, pivotX = 0, pivotY = 0, color = '#FFFFFFFF', layer = 0}
local surfaceOptions = {source = {0, 0, 0, 0}, width = 0, height = 0, pivotX = 0, pivotY = 0, color = '#FFFFFFFF', layer = 0}

function Scenery.drawImage(image, x, y, width, height, color, layer)
    options.width, options.height, options.color, options.layer = width, height, color or '#FFFFFFFF', layer
    graphics2d.draw(image, x, y, options)
end

-- Repeats an image along the whole width the camera shows, from `x` with a scroll that moves it as far layers move.
function Scenery.drawRow(image, y, width, height, scroll, color, layer)
    local bounds = graphics2d.canvasBounds()
    local first = math.floor((bounds.x - scroll) / width) * width + scroll
    for x = first, bounds.x + bounds.width, width do
        Scenery.drawImage(image, x, y, width, height, color, layer)
    end
end

-- Draws the day sky, the clouds, the mountains and the hills behind a stage whose ground lies at `groundY`. The table `settings` takes `hills = false` for a stage without them, `parallax`, how far the far layers follow the camera from 0 to 1, and the `layer` of the sky, with every other layer above it.
function Scenery.sky(camera, groundY, settings)
    settings = settings or {}
    local layer = settings.layer or -900
    local bounds = graphics2d.canvasBounds()
    local sky = Scenery.gradient('sky', {{0, Scenery.skyTop}, {1, Scenery.skyBottom}})
    local top = math.min(bounds.y, groundY - 800)
    Scenery.drawImage(sky, bounds.x, top, bounds.width, groundY - top, nil, layer)
    area[1], area[2], area[3], area[4] = bounds.x, groundY, bounds.width, math.max(0, bounds.y + bounds.height - groundY)
    fillOrder.layer = layer
    graphics2d.drawRect(area, Scenery.skyBottom, fillOrder)

    local parallax = settings.parallax or 0
    local x = camera.position.x * parallax
    local clouds = Scenery.texture('clouds', 'camera-2d/clouds.png')
    local drift = x * 0.92 + haylen.elapsed() * 12
    local first = math.floor((bounds.x - drift - 400) / Scenery.cloudPeriod) * Scenery.cloudPeriod + drift
    for start = first, bounds.x + bounds.width, Scenery.cloudPeriod do
        for _, cloud in ipairs(Scenery.clouds) do
            local source = cloud.source
            cloudOptions.source, cloudOptions.width, cloudOptions.height, cloudOptions.layer = source, source[3] * cloud.scale, source[4] * cloud.scale, layer + 2
            graphics2d.draw(clouds, start + cloud.x, math.max(groundY + cloud.y, bounds.y + cloud.top), cloudOptions)
        end
    end
    Scenery.drawRow(Scenery.texture('mountains', 'camera-2d/mountains.png'), groundY - 380, 820, 367, x * 0.85, '#80FFFFFF', layer + 1)
    if settings.hills ~= false then
        Scenery.drawRow(Scenery.texture('hills', 'camera-2d/hills.png'), groundY - 300, 760, 373, x * 0.65, '#FFFFFFFF', layer + 3)
    end
end

-- Draws the grassy ground strip with its surface at `y`, from `left` to `right`, or across all the camera shows, and the dirt below it down to the bottom of the view.
function Scenery.ground(y, left, right, layer)
    layer = layer or -10
    local bounds = graphics2d.canvasBounds()
    left = math.max(left or bounds.x, bounds.x - 600)
    right = math.min(right or (bounds.x + bounds.width), bounds.x + bounds.width + 600)
    local scale = Scenery.groundScale
    local width, height = 1076 * scale, 256 * scale
    local top = y - Scenery.groundSurface * scale
    local image = Scenery.texture('ground', 'camera-2d/ground.png')
    local first = math.floor(left / width) * width
    graphics2d.pushClip({left, bounds.y, right - left, bounds.height})
    for x = first, right, width do
        Scenery.drawImage(image, x, top, width, height, nil, layer)
    end
    graphics2d.popClip()
    local soil = Scenery.surfaces.soil
    local below, depth = top + height - 1, math.max(0, bounds.y + bounds.height - top - height + 1)
    local source = surfaceOptions.source
    source[1], source[2], source[3], source[4] = left / soil.scale, below / soil.scale, (right - left) / soil.scale, depth / soil.scale
    surfaceOptions.width, surfaceOptions.height, surfaceOptions.color, surfaceOptions.layer = right - left, depth, '#FFFFFFFF', layer
    graphics2d.draw(Scenery.texture('soil', soil.path, 'repeat'), left, below, surfaceOptions)
end

-- A stroke along a surface runs from right to left, so the top of a band of the ground strip faces up.
function Scenery.along(points, offset)
    local flat = {}
    for index = #points, 1, -1 do
        flat[#flat + 1] = points[index][1]
        flat[#flat + 1] = points[index][2] + offset
    end
    return flat
end

-- Returns a stroke along `points` with the rows of the ground strip from `top` down `height` rows, whose middle row follows the points offset as far as that row lies below the grass surface.
function Scenery.strip(points, name, top, height)
    local scale = Scenery.groundScale
    local width = (height + Scenery.bandPadding * 2) * scale
    return {surface = Scenery.along(points, (top + height / 2 - Scenery.groundSurface) * scale), stroke = {width = width, texture = Scenery.band(name, top, height), textureMode = 'tile', textureLength = 1076 * scale, join = 'round', layer = 0}}
end

-- Returns the painted grass along `points`, a list of `{x, y}` from left to right, which `Scenery.drawGrass` draws on top of ground of any material.
function Scenery.newGrass(points)
    local grass = Scenery.strip(points, 'grass', 0, 124)
    grass.stroke.cap = 'round'
    return grass
end

function Scenery.drawGrass(grass, layer)
    grass.stroke.layer = layer or -9
    graphics2d.drawStroke(grass.surface, grass.stroke)
end

-- Returns a mesh that fills a polygon, a list of `{x, y}`, with a painted surface of `Scenery.surfaces` tinted by `color`, which repeats in world space so neighboring shapes meet without a seam.
function Scenery.newSurface(points, name, color)
    local surface = Scenery.surfaces[name]
    local image = Scenery.texture(name, surface.path, 'repeat')
    local units = image.width * surface.scale
    local vertices = {}
    for index, point in ipairs(points) do
        vertices[index] = {x = point[1], y = point[2], u = point[1] / units, v = point[2] / units, color = color}
    end
    return graphics2d.newMesh(image, vertices, m.triangulate(points))
end

-- Returns the layers of dirt of the ground strip along a surface, a list of `{x, y}` from left to right, which `Scenery.drawLayers` draws under the grass.
function Scenery.newLayers(points)
    return Scenery.strip(points, 'dirt', 112, 144)
end

function Scenery.drawLayers(layers, layer)
    layers.stroke.layer = layer or -10
    graphics2d.drawStroke(layers.surface, layers.stroke)
end

-- Returns terrain whose surface follows `points`, a list of `{x, y}` from left to right, which `Scenery.drawTerrain` draws: the layers of dirt along the surface, the deep soil down to `bottom`, far below the surface by default, and the painted grass along the top.
function Scenery.newTerrain(points, bottom)
    local lowest = -math.huge
    local fill = {}
    for index, point in ipairs(points) do
        fill[index] = {point[1], point[2]}
        lowest = math.max(lowest, point[2])
    end
    bottom = bottom or lowest + 4000
    fill[#fill + 1] = {points[#points][1], bottom}
    fill[#fill + 1] = {points[1][1], bottom}
    return {fill = Scenery.newSurface(fill, 'soil'), layers = Scenery.newLayers(points), grass = Scenery.newGrass(points)}
end

function Scenery.drawTerrain(terrain, layer)
    layer = layer or -10
    fillOrder.layer = layer
    terrain.fill:draw(0, 0, fillOrder)
    Scenery.drawLayers(terrain.layers, layer)
    Scenery.drawGrass(terrain.grass, layer + 1)
end

local maskShape
local maskOrder = {layer = 0}

function Scenery.drawMaskShape()
    graphics2d.drawPolygon(maskShape, '#FFFFFFFF')
end

-- Draws a painted surface of `Scenery.surfaces` over all the camera shows, tinted by `color`, such as inside a mask that gives it its outline.
function Scenery.drawPattern(name, color, layer)
    local surface = Scenery.surfaces[name]
    local bounds = graphics2d.canvasBounds()
    local source = surfaceOptions.source
    source[1], source[2], source[3], source[4] = bounds.x / surface.scale, bounds.y / surface.scale, bounds.width / surface.scale, bounds.height / surface.scale
    surfaceOptions.width, surfaceOptions.height, surfaceOptions.color, surfaceOptions.layer = bounds.width, bounds.height, color or '#FFFFFFFF', layer or 0
    graphics2d.draw(Scenery.texture(name, surface.path, 'repeat'), bounds.x, bounds.y, surfaceOptions)
end

-- Fills a shape that changes, a polygon or a list of outlines with holes, with a painted surface of `Scenery.surfaces` tinted by `color`, through a mask, so its edges stay smooth however the outline moves.
function Scenery.drawSurface(shape, name, color, layer)
    maskShape, maskOrder.layer = shape, layer or 0
    graphics2d.pushMask(Scenery.drawMaskShape, maskOrder)
    Scenery.drawPattern(name, color, 0)
    graphics2d.popMask()
    maskShape = nil
end

local wave = {}
local surf = {0.75, 0.95, 1, 1}
local foam = {width = 1, color = '#CCFFFFFF', join = 'round', cap = 'round', count = 2, layer = 0}

-- Draws water from `left` to `right` whose surface lies at `y`, with waves that roll along it and the deep water down to the bottom of the view. The table `settings` takes the `layer`, which is in front of the scenery by default so bodies sink behind its surface, and `alpha` for water that shows what is in it.
function Scenery.water(left, right, y, settings)
    settings = settings or {}
    local layer = settings.layer or 20
    local bounds = graphics2d.canvasBounds()
    local bottom = bounds.y + bounds.height + 40
    local alpha = settings.alpha or 0.85
    local deep = Scenery.gradient('water', {{0, '#FF38C2D2'}, {1, '#FF1C6E9A'}})
    Scenery.drawImage(deep, left, y, right - left, bottom - y, {1, 1, 1, alpha}, layer)
    local time = haylen.elapsed()
    local step = 24
    local count = 0
    for x = left, right + step - 1, step do
        local px = math.min(x, right)
        count = count + 1
        wave[count * 2 - 1] = px
        wave[count * 2] = y + math.sin(px * 0.02 + time * 2.2) * 4 + math.sin(px * 0.047 - time * 1.3) * 2.5
    end
    local unit = graphics2d.canvasUnitSize()
    foam.count, foam.layer = count, layer + 1
    surf[4] = alpha
    foam.width, foam.color = 8 * unit, surf
    graphics2d.drawStroke(wave, foam)
    foam.width, foam.color = 3 * unit, '#E6FFFFFF'
    graphics2d.drawStroke(wave, foam)
end

-- Returns a white glow that fades from its middle to its edge, which tints and additive blending turn into lamps, air around planets and nebulae.
function Scenery.glow()
    if not textures.glow then
        local image = graphics.newImage(128, 128)
        image:fillGradient({kind = 'radial', stops = {{0, '#FFFFFFFF'}, {1, '#00FFFFFF'}}})
        textures.glow = graphics.newTexture(image, {filter = 'linear'})
    end
    return textures.glow
end

local starOrder = {layer = 0, blend = 'alpha'}
local starColor = {1, 1, 1, 1}
local nebulae = {{0.2, 0.25, 900, '#33A070FF'}, {0.8, 0.7, 1100, '#2A40A0FF'}, {0.55, 0.1, 700, '#26FF7AC8'}}

-- Draws a deep night sky with soft nebulae and twinkling stars behind a stage in space.
function Scenery.space(layer)
    layer = layer or -900
    local bounds = graphics2d.canvasBounds()
    Scenery.drawImage(Scenery.gradient('space', {{0, '#FF121430'}, {0.6, '#FF1B1E4A'}, {1, '#FF28235A'}}), bounds.x, bounds.y, bounds.width, bounds.height, nil, layer)
    for _, nebula in ipairs(nebulae) do
        local size = nebula[3]
        Scenery.drawImage(Scenery.glow(), bounds.x + bounds.width * nebula[1] - size / 2, bounds.y + bounds.height * nebula[2] - size / 2, size, size, nebula[4], layer + 1)
    end

    local time = haylen.elapsed()
    local spacing = 140
    local firstX = math.floor(bounds.x / spacing) * spacing
    local firstY = math.floor(bounds.y / spacing) * spacing
    for gx = firstX, bounds.x + bounds.width, spacing do
        for gy = firstY, bounds.y + bounds.height, spacing do
            local seed = math.sin(gx * 12.9898 + gy * 78.233) * 43758.5453
            seed = seed - math.floor(seed)
            local sx = gx + seed * spacing
            local sy = gy + ((seed * 7.31) % 1) * spacing
            local twinkle = 0.55 + 0.45 * math.sin(time * (1 + seed * 2) + seed * 40)
            local size = 1.2 + seed * 2.6
            starOrder.layer, starOrder.blend = layer + 2, 'alpha'
            starColor[1], starColor[2], starColor[3], starColor[4] = 1, 1, 1, 0.35 + 0.5 * twinkle
            graphics2d.drawCircle(sx, sy, size, starColor, starOrder)
            if seed > 0.86 then
                starOrder.blend = 'additive'
                starColor[1], starColor[2], starColor[3], starColor[4] = 0.7, 0.8, 1, 0.14 * twinkle
                graphics2d.drawCircle(sx, sy, size * 3.5, starColor, starOrder)
            end
        end
    end
end

return Scenery
