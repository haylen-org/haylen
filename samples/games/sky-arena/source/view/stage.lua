-- Draws a match, whatever plays it. It reads the world alone and finds out by itself what happened since the last frame, so the three network models share every effect and sound.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local Art = require('view.art')
local Effects = require('view.effects')
local Labels = require('view.labels')
local Plane = require('rules.plane')
local Planes = require('view.planes')
local Ranks = require('rules.ranks')
local Sea = require('view.sea')
local Tracers = require('view.tracers')
local World = require('rules.world')
local sound = require('systems.sound')

-- The screen shows at most `width` by `height` units of the map, whatever its shape, so nobody sees further than the others. The names take `letters` units, and at least `points` on a small screen.
local Stage = {width = 2250, height = 1266, letters = 25, points = 11, kinds = {'star', 'wrench', 'fan', 'rapid', 'shield'}}
Stage.__index = Stage

-- With the option `quiet`, the stage plays no sound, as behind the menu, and `shift` moves its middle aside by a share of the screen.
function Stage.new(match, options)
    options = options or {}
    local camera = graphics2d.newCamera()
    camera.maxShakeAngle = 0.012
    return setmetatable({
        match = match, quiet = options.quiet, shift = options.shift or 0, camera = camera, sea = Sea.new(match.world.mode), effects = Effects.new(), tracers = Tracers.new(), labels = Labels.new(),
        poses = {}, shown = {}, loot = {}, balloons = {}, covers = {}, time = 0, radius = match.world.radius, reach = 1,
    }, Stage)
end

-- Returns the slot of the plane that the camera follows: the own one, or the leader behind the menu.
function Stage:focus()
    local world = self.match.world
    if self.match.slot then
        return self.match.slot
    end

    if not self.star or not world.planes[self.star] or world.planes[self.star].fallen == 1 then
        self.star = world.planes[world.crown] and world.crown or next(world.planes)
    end
    return self.star
end

function Stage:update(dt)
    local world = self.match.world
    self.time = self.time + dt
    self.radius = self.radius + (world.radius - self.radius) * math.min(1, dt * 6)
    self.sea:update(dt)
    for slot, plane in pairs(world.planes) do
        if world.roster[slot] then
            self:watch(slot, plane, world.roster[slot], dt)
        end
    end
    for slot in pairs(self.poses) do
        if not world.planes[slot] then
            self.poses[slot], self.shown[slot] = nil, nil
        end
    end

    self:watchLoot(world, dt)
    self.tracers:update(dt, world.planes, world.balloons, self.shown, function(x, y, slot, by)
        self:hit(x, y, slot, by)
    end)
    self.effects:update(dt)
    self:follow(dt)
    self.labels:arrange(world, self.shown, self.match.slot, self:letterSize(), dt)
end

-- Compares a plane with the last frame. A duel that rolls back may take a shot away again and bring it a moment later, which shows only once.
function Stage:watch(slot, plane, pilot, dt)
    local pose = self.poses[slot]
    if not pose then
        pose = Planes.newPose(plane)
        pose.falls, pose.rank = pilot.falls, Ranks.of(pilot.score)
        self.poses[slot] = pose
    end

    self:place(plane, pose.shown)
    self.shown[slot] = pose.shown
    if self:grew(pose, 'lives', plane.lives, dt) or (pose.down and plane.fallen == 0) then
        pose.angle, pose.trail = pose.shown.angle, {}
    end
    pose.down = plane.fallen > 0
    if self:grew(pose, 'shots', plane.shots, dt) and plane.fallen == 0 then
        self:fire(plane, pilot, pose)
    end
    if self:grew(pose, 'hits', plane.hits, dt) and slot == self.match.slot then
        pose.flash = 1
        self.camera:addTrauma(0.18)
        self:play('hurt', pose.shown)
    end
    if self:grew(pose, 'falls', pilot.falls, dt) then
        self:down(plane, pose)
    end
    self:smoke(plane, pilot, pose, dt)
    Planes.pose(plane, pose, dt)

    local rank = Ranks.of(pilot.score)
    if slot == self.match.slot and rank > pose.rank then
        self:play('rank')
        self.effects:gather(pose.shown.x, pose.shown.y, true)
    end
    pose.rank = rank
end

-- Tells whether a counter that starts again after 255 went on. One that went back follows after half a second.
function Stage:grew(pose, counter, value, dt)
    local ahead = (value - pose[counter]) % 256
    if ahead == 0 then
        return false
    elseif ahead < 128 then
        pose[counter], pose.behind[counter] = value, 0
        return true
    end

    pose.behind[counter] = (pose.behind[counter] or 0) + dt
    if pose.behind[counter] > 0.5 then
        pose[counter], pose.behind[counter] = value, 0
    end
    return false
end

function Stage:fire(plane, pilot, pose)
    local shown, own = pose.shown, plane.slot == self.match.slot
    self.tracers:fire(plane, shown, Ranks.of(pilot.score))
    self.effects:flash(shown.x + math.cos(shown.angle) * 92, shown.y + math.sin(shown.angle) * 92, shown.angle)
    self:play('shot', shown, own and 0.55 or 0.3)
end

function Stage:down(plane, pose)
    local shown = pose.shown
    self.effects:blast(shown.x, shown.y, math.cos(shown.angle) * 260, math.sin(shown.angle) * 260)
    self:play('blast', shown)
    if plane.slot == self.match.slot then
        self.camera:addTrauma(0.8)
    end
end

-- Shows where a shot met something. What it did to the own plane only the count of its hits tells, which the host decides.
function Stage:hit(x, y, slot, by)
    self.effects:spark(x, y)
    local pose = self.poses[slot]
    if pose and slot ~= self.match.slot then
        pose.flash = 1
    end
    if by == self.match.slot then
        self:play('hit', {x = x, y = y})
    end
end

-- A plane that lost much of its strength leaves smoke behind, and one that falls leaves more and splashes into the sea.
function Stage:smoke(plane, pilot, pose, dt)
    local shown, health = pose.shown, Ranks[Ranks.of(pilot.score)].health
    local falling = plane.fallen > 0 and Plane.fallTime - plane.fallen < Planes.sink
    if pose.falling and plane.fallen > 0 and not falling then
        self.effects:splash(shown.x, shown.y)
        self:play('splash', shown)
    end
    pose.falling = falling

    pose.smoke = pose.smoke + dt
    if (falling and pose.smoke > 0.04) or (plane.fallen == 0 and plane.health < health * 0.45 and pose.smoke > 0.09) then
        pose.smoke = 0
        self.effects:smoke(shown.x - math.cos(shown.angle) * 50, shown.y - math.sin(shown.angle) * 50, falling and 0.5 or 0.26)
    elseif plane.fallen == 0 and plane.boost and pose.smoke > 0.05 then
        pose.smoke = 0
        self.effects:puff(shown.x - math.cos(shown.angle) * 88, shown.y - math.sin(shown.angle) * 88, 0.2, 0.7)
    end
end

-- Finds where a plane shows: between its last two steps, and next to its place while a correction fades. One that fell glides on along its course and keeps the angle that it showed last.
function Stage:place(plane, shown)
    local x, y, angle = plane.x, plane.y, plane.angle
    if plane.fallen > 0 then
        local steps = math.min(Planes.sink, Plane.fallTime - plane.fallen)
        local glide = steps * (1 - steps / Planes.sink * 0.5) * 6
        shown.x, shown.y = x + math.cos(angle) * glide, y + math.sin(angle) * glide
        return
    end

    if not plane.replicated then
        local back = 1 - self.match.alpha
        x, y, angle = x - math.cos(angle) * plane.speed * back, y - math.sin(angle) * plane.speed * back, angle - plane.turn * back
    end
    local offset = self.match.smoothing and self.match.smoothing.offsets[plane.slot]
    shown.x, shown.y, shown.angle = x + (offset and offset.x or 0), y + (offset and offset.y or 0), angle
end

-- Notes when each piece of loot and each balloon came and went. A piece that goes while a plane is near was gathered by it.
function Stage:watchLoot(world, dt)
    self:compare(self.loot, world.loot, dt, function(piece)
        for slot, shown in pairs(self.shown) do
            if (shown.x - piece.x) ^ 2 + (shown.y - piece.y) ^ 2 < 25600 and world.planes[slot].fallen == 0 then
                self.effects:gather(piece.x, piece.y, piece.kind == World.star)
                self:play(piece.kind == World.star and 'star' or 'power', piece, slot == self.match.slot and 1 or 0.3)
                return
            end
        end
    end)
    self:compare(self.balloons, world.balloons, dt, function(balloon)
        if balloon.health < 30 or Stage.isInside(self.view, balloon) then
            self.effects:blast(balloon.x, balloon.y, 0, 0)
            self:play('pop', balloon)
        end
    end)
end

function Stage:compare(known, list, dt, onGone)
    local here = {}
    for _, thing in pairs(list) do
        if thing.health ~= 0 then
            here[thing], known[thing] = true, (known[thing] or 0) + dt
        end
    end
    for thing in pairs(known) do
        if not here[thing] then
            known[thing] = nil
            onGone(thing)
        end
    end
end

function Stage.isInside(view, thing)
    return view ~= nil and thing.x > view.x and thing.x < view.x + view.width and thing.y > view.y and thing.y < view.y + view.height
end

-- Keeps the plane a little behind the middle of the screen, so the pilot sees more of where it flies. The view opens with the boost.
function Stage:follow(dt)
    local plane, shown = self.match.world.planes[self:focus()], self.shown[self:focus()]
    if not shown then
        return
    end

    self.reach = self.reach + ((plane.boost and 1.09 or 1) - self.reach) * math.min(1, dt * 2.5)
    local x, y = shown.x + math.cos(shown.angle) * 170, shown.y + math.sin(shown.angle) * 170
    local far = self.eyeX == nil or (x - self.eyeX) ^ 2 + (y - self.eyeY) ^ 2 > 1440000
    local share = far and 1 or 1 - math.exp(-dt * 5)
    self.eyeX, self.eyeY = (self.eyeX or x) + (x - (self.eyeX or x)) * share, (self.eyeY or y) + (y - (self.eyeY or y)) * share

    local visible = viewport.visibleRect()
    local zoom = math.max(visible.width / (Stage.width * self.reach), visible.height / (Stage.height * self.reach))
    self.camera.zoom = {zoom, zoom}
    self.camera.position = {self.eyeX - self.shift * visible.width / zoom, self.eyeY}
    self.camera:update(dt)
    self.view = {x = self.camera.x - visible.width / zoom / 2, y = self.camera.y - visible.height / zoom / 2, width = visible.width / zoom, height = visible.height / zoom}
    if not self.quiet then
        audio.setListener(self.camera:audioListener())
    end
end

function Stage:play(name, place, volume)
    if not self.quiet then
        sound.play(name, {x = place and place.x, y = place and place.y, volume = volume})
    end
end

-- Returns the size of the names in units of the map, which grows where the screen is small.
function Stage:letterSize()
    return math.max(Stage.letters, Stage.points * window.pixelDensity() / (viewport.pixelsPerUnit() * self.camera.zoom.x))
end

function Stage:drawLabel(slot, size)
    local world, x = self.match.world, self.shown[slot].x
    local clear = self:clearance(self.camera:worldToScreen(x, self.shown[slot].y - 110))
    self.labels:draw(world.planes[slot], world.roster[slot], x, size, slot == self.match.slot, clear)
end

-- Returns 1 for a place of the screen away from the HUD, 0 for one under it and the way between them over a short distance.
function Stage:clearance(x, y)
    local clear = 1
    for _, cover in ipairs(self.covers) do
        local offX = math.max(cover.x - x, x - cover.x - cover.width) - 70
        local offY = math.max(cover.y - y, y - cover.y - cover.height) - 16
        clear = math.min(clear, math.max(0, math.max(offX, offY) / 50))
    end
    return clear
end

function Stage:draw()
    if not self.view then
        return
    end

    local world, view = self.match.world, self.view
    local wide = {x = view.x - 40, y = view.y - 40, width = view.width + 80, height = view.height + 80}
    graphics2d.beginWorld(self.camera)
    self.sea:draw(wide)
    self.sea:drawStorm(wide, self.radius)
    self:drawBalloons(world, wide)
    self:drawLoot(world, wide)
    local size = self:letterSize()
    for slot, plane in pairs(world.planes) do
        local pose, pilot = self.poses[slot], world.roster[slot]
        if pose and pilot and slot ~= self.match.slot and Sea.shows(wide, pose.shown.x, pose.shown.y, 260) then
            Planes.draw(plane, pilot, pose)
            self:drawLabel(slot, size)
        end
    end

    local own = self.match.slot
    if own and self.poses[own] and world.roster[own] then
        Planes.draw(world.planes[own], world.roster[own], self.poses[own])
        self:drawLabel(own, size)
    end
    self.tracers:draw(own)
    self.effects:draw()
end

function Stage:drawLoot(world, view)
    for _, piece in pairs(world.loot) do
        local age = self.loot[piece]
        if age and Sea.shows(view, piece.x, piece.y, 260) then
            local out = math.min(1, age / 0.35)
            out = 1 - (1 - out) * (1 - out)
            local x, y = piece.fromX + (piece.x - piece.fromX) * out, piece.fromY + (piece.y - piece.fromY) * out
            local bob = math.sin(self.time * 4 + piece.x) * 5
            local name = Stage.kinds[piece.kind]
            local size = piece.kind == World.star and 0.62 or 0.62 + math.sin(self.time * 5 + piece.y) * 0.02
            Art.draw(name, x + 18, y + 26, size * out * 0.9, {color = '#47001A3C', layer = 4})
            Art.draw(name, x, y + bob, size * out, {rotation = piece.kind == World.star and math.sin(self.time * 2 + piece.x) * 0.25 or 0, layer = 5})
        end
    end
end

function Stage:drawBalloons(world, view)
    for _, balloon in pairs(world.balloons) do
        local age = self.balloons[balloon]
        if age and Sea.shows(view, balloon.x, balloon.y, 300) then
            local size = math.min(1, 0.3 + age) * (0.86 + math.sin(self.time * 1.6 + balloon.x) * 0.02)
            Art.draw('balloon', balloon.x + 110, balloon.y + 140, size * 0.9, {color = '#47001A3C', layer = 4})
            Art.draw('balloon', balloon.x, balloon.y, size, {rotation = math.sin(self.time * 0.5 + balloon.y) * 0.1, layer = 5})
        end
    end
end

return Stage
