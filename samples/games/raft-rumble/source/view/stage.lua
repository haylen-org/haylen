-- Draws a match, whatever plays it. It reads the world alone and finds out by itself what happened since the last frame, so the three network models share every effect and sound.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local viewport = require('haylen.viewport')

local Effects = require('view.effects')
local Rider = require('rules.rider')
local Riders = require('view.riders')
local Water = require('view.water')
local sound = require('systems.sound')

local Stage = {counters = {'hits', 'falls'}}
Stage.__index = Stage

-- With the option `quiet`, the stage plays no sound and names nobody, as behind the menu.
function Stage.new(match, options)
    options = options or {}
    Riders.load()
    return setmetatable({
        match = match,
        quiet = options.quiet,
        shift = options.shift or 0,
        camera = graphics2d.newCamera(),
        effects = Effects.new(),
        views = {},
        stars = {},
        order = {},
        time = 0,
        radius = match.world.radius,
        raft = assets.vectorImage('world/raft.svg'),
        star = assets.vectorImage('world/star.svg'),
        font = assets.font('fonts/lilita-one-regular.ttf'),
    }, Stage)
end

function Stage:update(dt)
    local world = self.match.world
    self.time = self.time + dt
    self.radius = self.radius + (world.radius - self.radius) * math.min(1, dt * 8)
    for slot, rider in pairs(world.riders) do
        local view = self.views[slot]
        if not view or view.name ~= rider.name then
            view = {name = rider.name, time = slot * 0.7, lean = 0, hits = rider.hits, falls = rider.falls, behind = 0}
            self.views[slot] = view
        end
        self:watch(rider, view, dt)
        Riders.pose(rider, view, dt)
    end
    for slot in pairs(self.views) do
        if not world.riders[slot] then
            self.views[slot] = nil
        end
    end

    self:watchStars(world)
    self.effects:update(dt)
    self.camera:update(dt)
end

-- Compares a rider with the last frame. A duel that rolls back may take a hit away again and bring it a moment later, which shows only once.
function Stage:watch(rider, view, dt)
    local x, y = self:place(rider)
    for _, counter in ipairs(Stage.counters) do
        local ahead = (rider[counter] - view[counter]) % 256
        if ahead > 0 and ahead < 128 then
            view[counter], view.behind = rider[counter], 0
            self:show(counter, rider, x, y)
        elseif ahead ~= 0 then
            view.behind = view.behind + dt
            if view.behind > 0.5 then
                view[counter], view.behind = rider[counter], 0
            end
        end
    end

    if rider.dash > 0 then
        if not view.dashing then
            self:play('dash', rider)
        end
        self.effects:puff(x, y)
    end
    view.dashing = rider.dash > 0
end

function Stage:show(counter, rider, x, y)
    if counter == 'falls' then
        self.effects:splash(x * 1.12, y * 1.16)
        self:play('splash', rider)
    else
        self.effects:bump(x, y - 40)
        self:play('hit', rider)
        if rider.slot == self.match.slot then
            self.camera:addTrauma(0.35)
        end
    end
end

function Stage:watchStars(world)
    for slot, star in ipairs(world.stars) do
        if self.stars[slot] and not star.present and world.phase == 'play' then
            self.effects:sparkle(star.x, star.y - 30)
            self:play('star')
        end
        self.stars[slot] = star.present
    end
end

-- The sounds of the other riders stay behind the own ones.
function Stage:play(name, rider)
    if not self.quiet then
        sound.play(name, rider and rider.slot ~= self.match.slot and 0.45 or 1)
    end
end

-- Returns where a rider shows: between its last two steps, and next to its place while a correction fades. The water carries a rider that fell clear of the rope.
function Stage:place(rider)
    if rider.fallen > 0 then
        local distance = math.max(1, math.sqrt(rider.x * rider.x + rider.y * rider.y))
        local drift = 1 + (70 + 60 * math.max(0, rider.y) / distance) * math.min(1, (Rider.fallTime - rider.fallen) / 12) / distance
        return rider.x * drift, rider.y * drift
    end

    local offset = self.match.smoothing and self.match.smoothing.offsets[rider.slot]
    local back = 1 - self.match.alpha
    return rider.x - rider.vx * back + (offset and offset.x or 0), rider.y - rider.vy * back + (offset and offset.y or 0)
end

function Stage:draw()
    local visible = viewport.visibleRect()
    local reach = self.match.world.radius
    local zoom = math.min((visible.height - (self.quiet and 60 or 130)) / (reach * 2 + 190), visible.width * (0.5 - self.shift) / (reach + 85))
    self.camera.zoom = {zoom, zoom}
    self.camera.position = {-self.shift * visible.width / zoom, self.quiet and -24 or -56}
    graphics2d.beginWorld(self.camera)
    local width, height = visible.width / zoom, visible.height / zoom
    Water.draw(self.time, self.camera.x - width / 2, self.camera.y - height / 2, width, height)
    self:drawRaft()
    self:drawRiders()
    self.effects:draw()
end

function Stage:drawRaft()
    local radius = self.radius + 22
    for index = 0, 1 do
        local swell = (self.time * 0.35 + index * 0.5) % 1
        graphics2d.drawRing(0, 14, radius + 20 + swell * 60, 8 * (1 - swell) + 2, string.format('#%02XFFFFFF', math.floor((1 - swell) * 150)))
    end

    graphics2d.drawCircle(0, 34, radius + 14, '#401E1B33')
    graphics2d.drawCircle(0, 20, radius + 6, '#FF1E1B33')
    graphics2d.drawCircle(0, 20, radius, '#FF7A4A2B')
    local size = radius * 1024 / 470
    graphics2d.drawVector(self.raft, 0, 0, {width = size, height = size, layer = 1})
end

-- Draws the stars and the riders from the back to the front, so the ones in front cover the ones behind.
function Stage:drawRiders()
    local world, order = self.match.world, self.order
    for index = #order, 1, -1 do
        order[index] = nil
    end
    for slot, rider in pairs(world.riders) do
        local x, y = self:place(rider)
        order[#order + 1] = {y = y, x = x, rider = rider, view = self.views[slot]}
    end
    for slot, star in ipairs(world.stars) do
        if star.present then
            order[#order + 1] = {y = star.y, x = star.x, star = slot}
        end
    end
    table.sort(order, function(first, second)
        return first.y < second.y
    end)

    for _, item in ipairs(order) do
        if item.star then
            self:drawStar(item)
        elseif item.view then
            Riders.draw(item.rider, item.view, item.x, item.y)
        end
    end
    for _, item in ipairs(order) do
        if item.view and not self.quiet and item.rider.fallen == 0 then
            self:drawName(item)
        end
    end
end

function Stage:drawStar(item)
    local rise = math.sin(self.time * 4 + item.star) * 6
    graphics2d.drawEllipse(item.x, item.y + 4, 22 - rise * 0.4, 9 - rise * 0.2, '#4D1E1B33', {layer = 2})
    graphics2d.drawVector(self.star, item.x, item.y - 34 - rise, {pivotX = 0.5, pivotY = 0.5, width = 62, height = 62, rotation = math.sin(self.time * 2 + item.star) * 0.15, layer = 3})
end

function Stage:drawName(item)
    local own = item.rider.slot == self.match.slot
    local top = item.y - 128
    graphics2d.drawText(self.font, item.rider.name, item.x, top, {size = 25, color = own and '#FFFFC93C' or '#FFFFFFFF', outlineWidth = 4, outlineColor = '#FF1E1B33', anchor = {0.5, 1}, layer = 5})
    if own then
        local y = top - 38 + math.sin(self.time * 6) * 5
        graphics2d.drawPolygon({{item.x - 17, y - 14}, {item.x + 17, y - 14}, {item.x, y + 12}}, '#FF1E1B33', {layer = 5})
        graphics2d.drawPolygon({{item.x - 9, y - 10}, {item.x + 9, y - 10}, {item.x, y + 5}}, '#FFFFC93C', {layer = 5})
    end
end

return Stage
