local audio = require('haylen.audio')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')
local tween = require('haylen.tween')
local ui = require('haylen.ui')
local Arena = require('match.arena')
local ReplicatedMatch = require('match.replicated-match')
local Shells = require('match.shells')

-- One round: the players walk over the beach, and each side shows what the host decided.
local Round = haylen.class('Round')

function Round:init(peer, hosts)
    self.match, self.hosts = ReplicatedMatch.new(peer, hosts), hosts
    self.shells, self.pulse, self.steps = 0, 1, 0
end

function Round:load()
    self.camera = graphics2d.newCamera()
    self.camera.position = m.vec2(Arena.width / 2, Arena.height / 2)
    self.camera.zoom = m.vec2(1.8, 1.8)
    self.beach = Shells.new(scene.world(self), Arena.width, Arena.height)

    local dot = graphics.newImage(32, 32)
    dot:fillGradient({kind = 'radial', stops = {{0, '#FFFFFFFF'}, {1, '#00FFFFFF'}}})
    self.spray = particles2d.newEmitter({texture = graphics.newTexture(dot, {filter = 'linear'}), rate = 0, lifetime = {0.3, 0.6}, speed = {40, 140}, spread = math.pi * 2, startSize = 14, endSize = 2, colors = {'#FFDDF6FF', '#00DDF6FF'}, maxParticles = 200})

    local samples = {}
    for index = 1, 2205 do
        samples[index] = string.pack('<f', math.sin(index / 22050 * 660 * 2 * math.pi) * (1 - index / 2205) * 0.3)
    end
    self.ping = audio.newSound(table.concat(samples), {format = 'float32', sampleRate = 22050, channels = 1})
end

function Round:enter()
    self.gui = ui.mount(ui.safeArea{ui.row{padding = 24, gap = 24, ui.label{id = 'players', text = 'Waiting', font = 'heading'}, ui.spacer{grow = 1}, ui.label{id = 'shells', text = '0 shells', font = 'heading'}}}, {owner = self})
    timer.every(0.5, function() self:wave() end, {owner = self})
    tween.to(self, 0.4, {pulse = 1.25}, {loopMode = 'pingPong', repeatCount = -1, owner = self})
end

function Round:wave()
    if self.finished then
        return
    end

    self.beach:wave(400)
    self.shells = self.shells + 1
    self.gui:set('shells', {text = string.format('%d shells', self.shells)})
    audio.play(self.ping, {pitchVariation = 0.05})
    for _, player in pairs(self.match.players) do
        self.spray.position = {player.x, player.y}
        self.spray:burst(8)
    end
end

function Round:buttons()
    local x, y = input.vector('move')
    return (x > 0.5 and 1 or 0) | (x < -0.5 and 2 or 0) | (y > 0.5 and 4 or 0) | (y < -0.5 and 8 or 0)
end

function Round:fixedUpdate(step)
    self.beach:step(step)
end

function Round:update(dt)
    self.match:update(dt, self:buttons())
    self.spray:update(dt)

    local count = 0
    for _ in pairs(self.match.players) do
        count = count + 1
    end
    if count ~= self.count then
        self.count = count
        self.gui:set('players', {text = string.format('%d players', count)})
    end

    if input.pressed('leave') or self.match.ended then
        self:finish()
    end
end

function Round:finish()
    if self.finished then
        return
    end

    self.finished = true
    local best = storage.readSlot('best')
    if not best or best.shells < self.shells then
        storage.writeSlot('best', {shells = self.shells}, {summary = {shells = self.shells}})
    end
    scene.replace(Round.lobby)
end

function Round:exit()
    self.match:close()
end

function Round:render()
    graphics2d.beginWorld(self.camera)
    graphics2d.drawRect({0, 0, Arena.width, Arena.height}, '#E8D3A0')
    for _, shell in ipairs(self.beach.list) do
        graphics2d.drawCircle(shell.position.x, shell.position.y, 9, '#F7F1E3')
    end
    for _, player in pairs(self.match.players) do
        local own = player.owner == self.match.peer.localPlayer
        graphics2d.drawCircle(player.x, player.y, 18, own and '#F2B23A' or '#5BB8F0')
        if own then
            graphics2d.drawRing(player.x, player.y, 24 * self.pulse, 3, '#FFFFFF')
        end
    end
    self.spray:draw()
end

return Round
