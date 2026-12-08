-- A HUD over a 3D view: a village in 3D with gold coins to collect, under a HUD of the UI and of the 2D renderer. A label of the UI counts the coins, and the 2D renderer draws a compass that turns with the camera and a minimap of the village seen from above with the coins and the camera on it. The person collects a coin with a tap or the action button at the cross, turns the view, and shows or hides each part of the HUD.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local Village = require('categories.hybrid.village')
local shapes = require('categories.graphics-3d.shapes')

local HudOverView = haylen.class('HudOverView', Stage3D)

-- Where the coins stand, their radius and how high they float.
HudOverView.coins = {{0, 0}, {-1.2, 1.4}, {1.5, 0.6}, {-0.4, -2.6}, {4.6, 1}, {-4.7, 0.4}, {1.2, 4.6}, {-1.6, -5.2}}
HudOverView.coinRadius = 0.28
HudOverView.coinHeight = 0.6

-- The sizes of the compass and the minimap and the room around them, in the units of the screen.
HudOverView.compassRadius = 44
HudOverView.mapSize = 180
HudOverView.margin = 16

HudOverView.code = [[
graphics3d.render(world, camera)
graphics2d.beginScreen({order = 1})
local heading = math.atan(camera.forward.x, -camera.forward.z)
graphics2d.drawLine(x, y, x - math.sin(heading) * 34, y - math.cos(heading) * 34, 4, red)
gui:set('coins', {text = 'Coins 0 of 8'})]]

function HudOverView:enter()
    local world = self:renderWorld()
    self.village = Village({world = world})
    self.coinMesh = shapes.sphere(HudOverView.coinRadius)
    self.gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.25, a = 1}, metallic = 1, roughness = 0.3, emissiveColor = {r = 1, g = 0.7, b = 0.2, a = 1}, emissiveStrength = 0.4})
    self.time = 0
    self.collected = 0
    self.parts = {compass = true, map = true, counter = true}
    self.coinsOut = {}
    self.orbit:frame(m.box({-5, 0, -5.5}, {5, 3, 5}))

    self:frame({
        hint = 'The 3D view draws first and the HUD over it: the counter is a label of the UI and the compass and the minimap are drawn by the 2D renderer, so both stay sharp and flat whatever the camera does.',
        act = 'Collect a coin',
        controls = {
            ui.toggle{id = 'counter', text = 'Coin counter', checked = true, onChange = function(event) self:show('counter', event.checked) end},
            ui.toggle{id = 'compass', text = 'Compass', checked = true, onChange = function(event) self:show('compass', event.checked) end},
            ui.toggle{id = 'map', text = 'Minimap', checked = true, onChange = function(event) self:show('map', event.checked) end},
            ui.button{id = 'again', text = 'Scatter the coins again', onClick = function() self:scatter() end},
        },
        overlay = {
            ui.row{id = 'hud', anchor = 'topLeft', anchorTo = 'parent', margin = {HudOverView.margin, 0, 0, HudOverView.margin}, gap = 8, alignItems = 'center',
                ui.badge{id = 'coins', text = 'Coins 0 of 8', tone = 'warning', solid = true},
            },
        },
    })
    self:scatter()
end

-- Puts every coin back in the village.
function HudOverView:scatter()
    for _, coin in ipairs(self.coinsOut) do
        if coin.instance.valid then
            self:renderWorld():remove(coin.instance)
        end
    end
    self.coinsOut = {}
    for index, place in ipairs(HudOverView.coins) do
        local position = m.vec3(place[1], HudOverView.coinHeight, place[2])
        self.coinsOut[index] = {position = position, instance = self:renderWorld():add({mesh = self.coinMesh, materials = {self.gold}}), taken = false}
    end
    self.collected = 0
    self:count()
end

function HudOverView:show(part, on)
    self.parts[part] = on
    if part == 'counter' then
        self:set('hud', {visible = on})
    end
    self:showCode()
end

-- A tap or the action button collects the coin that the ray meets.
function HudOverView:act(ray)
    for _, coin in ipairs(self.coinsOut) do
        if not coin.taken and ray:cast(m.sphere(coin.position, HudOverView.coinRadius * 1.6)) then
            coin.taken = true
            self:renderWorld():remove(coin.instance)
            self.collected = self.collected + 1
            self:count()
            return
        end
    end
end

function HudOverView:count()
    self:set('coins', {text = string.format('Coins %d of %d', self.collected, #self.coinsOut)})
    self:showCode()
end

-- The direction the camera faces around the vertical, 0 toward the negative z axis, which the compass calls north.
function HudOverView:heading()
    local forward = self:eye().forward
    return math.atan(forward.x, -forward.z)
end

-- The card follows the parts of the HUD that show.
function HudOverView:showCode()
    local lines = {'graphics3d.render(world, camera) -- order 0', 'graphics2d.beginScreen({order = 1})'}
    if self.parts.compass then
        lines[#lines + 1] = 'local heading = math.atan(camera.forward.x, -camera.forward.z)'
        lines[#lines + 1] = 'graphics2d.drawLine(x, y, x - math.sin(heading) * 34, y - math.cos(heading) * 34, 4, red)'
    end
    if self.parts.map then
        lines[#lines + 1] = string.format('graphics2d.drawRect({x, y, %d, %d}, mapColor) -- the minimap', HudOverView.mapSize, HudOverView.mapSize)
    end
    if self.parts.counter then
        lines[#lines + 1] = string.format("gui:set('coins', {text = 'Coins %d of %d'})", self.collected, #self.coinsOut)
    end
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function HudOverView:update(dt)
    HudOverView.super.update(self, dt)
    self.time = self.time + dt
    local spin = m.fromAxisAngle(m.vec3(0, 1, 0), self.time * 2)
    for index, coin in ipairs(self.coinsOut) do
        if not coin.taken then
            local bob = math.sin(self.time * 2 + index) * 0.08
            coin.instance.transform = m.compose(coin.position + m.vec3(0, bob, 0), spin, m.vec3(1, 1, 0.35))
        end
    end
    self:status(string.format('Coins %d of %d, heading %.0f degrees', self.collected, #self.coinsOut, math.deg(self:heading()) % 360))
end

function HudOverView:render()
    self.village:sync()
    HudOverView.super.render(self)
end

function HudOverView:draw(area)
    local stage = self.stage
    if self.parts.compass then
        self:drawCompass(stage.x + stage.width - HudOverView.margin - HudOverView.compassRadius, stage.y + HudOverView.margin + HudOverView.compassRadius)
    end
    if self.parts.map then
        local size = HudOverView.mapSize
        self:drawMap(stage.x + stage.width - HudOverView.margin - size, stage.y + stage.height - HudOverView.margin - size, size)
    end
end

-- The compass turns against the camera, so its red needle always points north, and the letter N sits at its tip.
function HudOverView:drawCompass(x, y)
    local radius = HudOverView.compassRadius
    local heading = self:heading()
    local dx, dy = -math.sin(heading), -math.cos(heading)
    graphics2d.drawCircle(x, y, radius, '#C0101420', {layer = 40})
    graphics2d.drawRing(x, y, radius, 3, Test.ink, {layer = 41})
    graphics2d.drawLine(x - dx * (radius - 12), y - dy * (radius - 12), x, y, 4, Test.ink, {layer = 41})
    graphics2d.drawLine(x, y, x + dx * (radius - 12), y + dy * (radius - 12), 5, Test.red, {layer = 42})
    Test.caption('N', x + dx * (radius + 12), y + dy * (radius + 12), {size = 18, color = Test.red, anchor = {0.5, 0.5}, wrap = false, layer = 42})
end

-- Where a point of the village lands on the minimap, whose middle is the middle of the village.
function HudOverView.mapPoint(point, left, top, size)
    local scale = size / Village.size
    return left + size / 2 + point.x * scale, top + size / 2 + point.z * scale
end

-- The minimap shows the village from above with north up: the buildings as squares, the coins as gold dots and the camera as a dot with its view.
function HudOverView:drawMap(left, top, size)
    local scale = size / Village.size
    graphics2d.drawShape({left, top, size, size}, {kind = 'rectangle', radius = 12, color = '#C0203A28', borderWidth = 2, borderColor = Test.ink, layer = 40})
    for _, building in ipairs(self.village.buildings) do
        local box = building.box
        local x, y = HudOverView.mapPoint(box.min, left, top, size)
        graphics2d.drawRect({x, y, (box.max.x - box.min.x) * scale, (box.max.z - box.min.z) * scale}, '#FFE8D9B0', {layer = 41})
    end
    for _, coin in ipairs(self.coinsOut) do
        if not coin.taken then
            local x, y = HudOverView.mapPoint(coin.position, left, top, size)
            graphics2d.drawCircle(x, y, 4, Test.warm, {layer = 42})
        end
    end
    local eye = self:eye()
    local x, y = HudOverView.mapPoint(eye.position, left, top, size)
    x, y = m.clamp(x, left + 6, left + size - 6), m.clamp(y, top + 6, top + size - 6)
    local forward = m.vec3(eye.forward.x, 0, eye.forward.z):normalized()
    graphics2d.drawLine(x, y, x + forward.x * 22, y + forward.z * 22, 3, Test.accent, {layer = 43})
    graphics2d.drawCircle(x, y, 6, Test.accent, {layer = 43})
end

return HudOverView
