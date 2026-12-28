-- The scene of the app: the island with everything that shows it, the hands that shape it on a flat screen or in a session of XR, and the bar and the sounds around it. Both ways to visit share one island, so it goes on as the person puts the headset on.
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local xr = require('haylen.xr')

local Block = require('view.block')
local Cloud = require('view.cloud')
local Effects = require('view.effects')
local Garden = require('view.garden')
local Hud = require('ui.hud')
local Island = require('life.island')
local Launch = require('launch')
local Light = require('view.light')
local Menagerie = require('view.menagerie')
local Screen = require('hands.screen')
local Sound = require('sound')
local Stage = require('view.stage')
local Teleport = require('hands.teleport')
local Things = require('hands.things')
local VillageView = require('view.village')
local Visit = require('hands.visit')

local Atoll = {}

-- The exposure and the tone mapping of every view, which show the colors of the palette as they are.
Atoll.exposure = 1
Atoll.toneMapping = 'neutral'

-- The layers that the eyes see: the world and the brass of the arch, but not the sheet that only the rays of the controllers feel.
Atoll.layers = 1 | Light.brassLayer

-- Where the flat screen looks, from where and how near and how far they may go, in meters.
Atoll.view = {target = m.vec3(0, 0.03, 0), position = m.vec3(0, 0.70, 1.50), nearest = 0.55, farthest = 2.3}

-- The seconds that the island lived before the person finds it.
Atoll.before = 45

-- The seeds that fall before the person comes, and the seconds that the wave of their growth takes from the middle to the shore as the island shows.
Atoll.firstSeeds = 70
Atoll.wave = 2.5

function Atoll:load()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.island = Island()
    self.island:hurry(Atoll.before)
    self:plantFirst()
    self:openMoment(Launch.read(haylen.launchArguments()))
    self.light = Light(self.world, self.island.clock)
    self.stage = Stage(self.world)
    self.block = Block(self.world, self.island)
    self.garden = Garden(self.world, self.island)
    self.village = VillageView(self.world, self.island)
    self.menagerie = Menagerie(self.world, self.island)
    self.cloud = Cloud(self.world, self.island, self.block.heightField)
    self.effects = Effects(self.world)
    self.things = Things(self.island, self.cloud)
    self.teleport = Teleport(self.world, Teleport.bakeFloor(self))
    self.camera = graphics3d.newCamera({position = Atoll.view.position, target = Atoll.view.target, nearPlane = 0.02, farPlane = 60, exposure = Atoll.exposure, post = {toneMapping = Atoll.toneMapping}, layers = Atoll.layers})
    self.eyes = graphics3d.newCamera({position = Atoll.view.position, target = Atoll.view.target, nearPlane = 0.02, farPlane = 60, exposure = Atoll.exposure, layers = Atoll.layers})

    self.light:update()
    self.light:mirrorTerrace(self)

    -- The rain, the rainbow and the animals to come are in the world already, so they show at once when their time comes.
    graphics3d.prepareAsync(self.world, self.camera, {owner = self}):await()
end

-- Opens the moment that the launch arguments name.
function Atoll:openMoment(launch)
    for _ = 1, launch.after * 30 do
        self.island:update(1 / 30)
    end
    if launch.hour then
        self.island.clock:set(launch.hour)
    end
end

-- Sows the first plants, which spring up one after the other from the middle outward.
function Atoll:plantFirst()
    local plants = self.island.plants
    for _ = 1, Atoll.firstSeeds do
        local reach, angle = math.sqrt(plants.random:range(0, 1)), plants.random:range(0, 2 * math.pi)
        local plant = plants:sow(reach * 0.37 * math.cos(angle), reach * 0.37 * math.sin(angle))
        if plant then
            plant.bornAt = plant.bornAt + 0.3 + reach * Atoll.wave
        end
    end
end

function Atoll:enter()
    local view = Atoll.view
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = view.target, minDistance = view.nearest, maxDistance = view.farthest, minPitch = -1.35, maxPitch = -0.12})
    self.on = function(what, at, thing) self:hear(what, at, thing) end
    self.sound = Sound()
    self.hud = Hud(self, Visit.features, self.island.residents.met, function() self.sound:toggle() end)
    self.screen = Screen(self.world, self.island, self.things, self.cloud, self.camera, self.orbit, self.block.heightField, function() return self.hud.tool end, self.on)
    self.visit = Visit(self, self)
    events.on('residentActed', function(event) self:hear(event.what, event) end, {owner = self})
    events.on('residentMet', function() self.sound:play('welcome') end, {owner = self})
end

-- What the particles and the sounds make of what the hands and the animals do.
Atoll.answers = {
    raise = {particles = 'earth', rate = 0.5, tried = 'raise'},
    lower = {particles = 'earth', rate = 0.5, tried = 'lower'},
    grab = {sound = 'grab'},
    seed = {sound = 'seed'},
    sow = {sound = 'sow', particles = 'puff', count = 5, tried = 'plant'},
    refuse = {particles = 'earth', count = 6},
    lift = {sound = 'lift', voice = true},
    drop = {sound = 'drop', particles = 'puff', count = 4},
    time = {tried = 'time'},
    landed = {sound = 'sheep', particles = 'puff', count = 8},
    splashed = {sound = 'splash', particles = 'splash', count = 14},
    blew = {sound = 'spout', particles = 'spout', count = 26},
    built = {sound = 'build', particles = 'puff', count = 16},
}

function Atoll:hear(what, at, thing)
    local answer = Atoll.answers[what]
    local place = m.vec3(at.x, at.y, at.z)
    if answer.voice and (thing.kind == 'sheep' or thing.kind == 'duck') then
        self.sound:play(thing.kind, place)
    elseif answer.sound then
        self.sound:play(answer.sound, place)
    end
    if answer.count then
        self.effects:emit(answer.particles, place, answer.count)
    elseif answer.rate then
        self.effects:pour(answer.particles, what, place, answer.rate)
        self.sound:work()
    end
    if answer.tried then
        self.hud:done(answer.tried)
    end
end

-- Leaves only the island on its base in the room of the person.
function Atoll:setInRoom(inRoom)
    self.stage:setSurroundings(not inRoom)
    self.light.dome.visible = not inRoom
end

-- A session opens from the bar and ends from the bar, the sign, the headset or the system, so the scene follows the sessions of the app.
function Atoll:followSession()
    local session = xr.sessions()[1]
    if session and not self.visiting then
        self.visiting = true
        self.screen:rest()
        self.visit:begin(session)
    elseif self.visiting and self.visit:isOver() then
        self.visiting = false
        self.visit:finish()
    end
end

function Atoll:update(dt)
    self:followSession()
    if self.visiting then
        self.visit:update(dt)
    else
        self:followBar()
        self.screen:fit()
        self.screen:update(dt)
    end
    self:live(dt)
end

-- The shoulders of a gamepad and the play button of a remote go through the tools.
function Atoll:followBar()
    self.hud:fit()
    if input.pressed('nextTool') then
        self.hud:step(1)
    elseif input.pressed('previousTool') then
        self.hud:step(-1)
    end
end

function Atoll:live(dt)
    local darkness = self.island.clock:darkness()
    self.cloud:update(dt, self.visiting and self.visit:eye() or self.camera.position)
    if self.island.rain then
        self.hud:done('rain')
    end
    local stepped = self.island:update(dt)
    self.block:update(stepped)
    self.garden:update()
    self.village:update(darkness, self.effects, dt)
    self.menagerie:update()
    self.light:update()
    self.stage:update(darkness)
    self:lightFireflies(darkness, dt)
    self.effects:update(dt, self.light:shade())
    self.sound:update(dt, darkness, self.cloud.strength)
end

-- Fireflies dance over the flowers at night.
function Atoll:lightFireflies(darkness, dt)
    if darkness < 0.8 then
        return
    end
    for _, plant in ipairs(self.island.plants.list) do
        if plant.kind == 'flowers' then
            self.effects:pour('fireflies', plant, {x = plant.x, y = self.island.land:heightAt(plant.x, plant.z) + 0.02, z = plant.z}, 0.35 * dt)
        end
    end
end

-- The window of a computer shows what the person in the headset sees, while the runtime of the development runs draws the eyes into the window itself.
function Atoll:render()
    if self.visiting and self.visit.started then
        self.visit:render(self.visit.session.runtime == 'openXr' and haylen.platform ~= 'android')
        return
    end
    graphics3d.render(self.world, self.camera)
end

return Atoll
