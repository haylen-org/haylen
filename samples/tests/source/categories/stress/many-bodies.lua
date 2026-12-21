-- Many bodies: a toy bin that three chutes pour thousands of toys into, blocks, balls, gems and pills, every one a Box2D body of its own shape. A blast throws the toys apart, the bin shakes like a table in an earthquake, and the whole pile draws from one sprite batch that two calls move each frame. The camera fits the bin into the play area, and the wheel, a pinch or the right stick zooms in.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')
local ToyBin = require('categories.stress.toy-bin')

local ManyBodies = haylen.class('ManyBodies', Test)

ManyBodies.code = [[
local world = physics2d.world(scene.world(self), {interpolate = true})
world:addBody({shape = pill, friction = 0.5, contactEvents = false, hitEvents = true, sensorEvents = false})  -- Every pill shares one shape.
world:readTransforms(bodies, buffer, 1, true)  -- The interpolated place of every toy in one call.
batch:writeFields(buffer, {'x', 'y', 'rotation'})  -- The whole pile is one draw call.
world:explode({center = {x, y}, radius = 560, impulse = 360, falloff = 'linear'})
hitCount = hitCount + world:readHits(hits)  -- Every hit of the step in one call, into tables the list keeps.]]

ManyBodies.start = 3000
ManyBodies.step = 1000
ManyBodies.maximumZoom = 6
ManyBodies.zoomSpeed = 1.6
-- The atlas holds the toys in cells of 144 pixels, the plank and the chute, whose neck spans 0.35 of its width and covers the gap of its mouth.
ManyBodies.plankSource = {8, 584, 192, 192}
ManyBodies.chuteSource = {208, 584, 400, 329}
ManyBodies.chuteSize = {ToyBin.mouth / 0.35, ToyBin.mouth / 0.35 * 329 / 400}
ManyBodies.blastTime = 0.45
ManyBodies.sweepInterval = 0.5
ManyBodies.insideColor = '#FF2C2346'
ManyBodies.actions = {actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'axis:rightTrigger+'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'axis:leftTrigger+'}},
    {name = 'blast', type = 'button', bindings = {'key:b', 'button:west'}},
    {name = 'shake', type = 'button', bindings = {'key:k', 'button:rightStick'}},
    {name = 'zoom', type = 'axis', positive = {'key:e', 'axis:rightY-'}, negative = {'key:q', 'axis:rightY+'}},
}}

function ManyBodies:enter()
    self:hearInput({'mouseScroll'}, ManyBodies.zoomWithWheel)
    self.atlas = assets.texture('stress/playroom/playroom.png', {filter = 'linear', mipmaps = true})
    self.wallpaper = assets.texture('stress/playroom/wallpaper.png', {filter = 'linear', wrap = 'repeat'})
    self.bin = ToyBin.new(scene.world(self), self.atlas, m.random(11))
    self.bin:pour(ManyBodies.start)
    self.planks = graphics2d.newNineSlice(self.atlas, {source = ManyBodies.plankSource, borders = {40, 40, 40, 40}, fill = 'tile'})
    self.room = graphics2d.newParallax(self.wallpaper, {size = {256, 256}, repeatX = true, repeatY = true, scrollScale = {0.5, 0.5}})
    self.camera.anchor = 'center'
    self.camera.maxShakeOffset = 30
    local plank = ToyBin.plank
    self.binBounds = m.rect2d(-ToyBin.width / 2 - plank - 60, -ToyBin.height - plank - ManyBodies.chuteSize[2] - 40, ToyBin.width + plank * 2 + 120, ToyBin.height + plank * 2 + ManyBodies.chuteSize[2] + 100)
    self.camera.limits = self.binBounds
    self.zoomed = false
    self.pinchScale = 1
    self.blasts = {}
    self.sweep = 0
    self.stepTotal, self.steps = 0, 0
    self.hits, self.hitCount, self.hitSeconds = {}, 0, 0
    self.readout = Readout(self, {
        {id = 'toys', label = 'Toys'},
        {id = 'awake', label = 'Awake bodies'},
        {id = 'contacts', label = 'Contacts'},
        {id = 'hits', label = 'Hits each second'},
        {id = 'stepTime', label = 'Physics step'},
        {id = 'waiting', label = 'Waiting in the chutes'},
    })
    self:frame{
        hint = 'Plus and minus or the triggers pour and remove toys, B or the west button sets off a blast in the pile, and K or a click of the right stick shakes the bin. A click or a tap on the bin sets off a blast there, and the wheel, a pinch, Q and E or the right stick zoom.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Pour ' .. Readout.count(ManyBodies.step), variant = 'primary', grow = 1, onClick = function() self.bin:pour(ManyBodies.step) end},
                ui.button{id = 'remove', text = 'Remove ' .. Readout.count(ManyBodies.step), grow = 1, onClick = function() self.bin:remove(ManyBodies.step) end},
            },
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'blast', text = 'Blast', grow = 1, onClick = function() self:blastPile() end},
                ui.button{id = 'shake', text = 'Shake', grow = 1, onClick = function() self:shake() end},
                ui.button{id = 'fit', text = 'Fit view', grow = 1, onClick = function() self.zoomed = false end},
            },
        },
        focus = 'add',
    }
    self:loadActions(ManyBodies.actions)
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: pouring, a blast, a shake, removing toys and an empty bin.
function ManyBodies:tourSteps()
    local function step(change, text)
        return function()
            change()
            return string.format('%s, %s toys with %s waiting', text, Readout.count(self.bin:count()), Readout.count(self.bin.pending))
        end
    end
    return {
        step(function() end, 'pouring'),
        step(function() self.bin:pour(ManyBodies.step) end, 'pouring more'),
        step(function() end, 'settling'),
        step(function() self:blastPile() end, 'a blast'),
        step(function() self:shake() end, 'a shake'),
        step(function() self:blastAt(0, -200) end, 'a blast at the floor'),
        step(function() self.bin:remove(ManyBodies.step) end, 'removing'),
        step(function() self.bin:remove(self.bin:count() + self.bin.pending) end, 'an empty bin'),
        step(function() self.bin:pour(ManyBodies.step) end, 'pouring again'),
    }
end

function ManyBodies:blastAt(x, y)
    local reached = self.bin:explode(x, y)
    self.blasts[#self.blasts + 1] = {x = x, y = y, age = 0}
    self.camera:addTrauma(math.min(0.7, 0.3 + reached / 4000))
end

-- A blast at a random toy of the pile, for the keyboard, gamepads and remotes.
function ManyBodies:blastPile()
    local count = self.bin:count()
    if count == 0 then
        self:blastAt(0, -ToyBin.height / 2)
        return
    end
    local body = self.bin.bodies[self.bin.random:integer(1, count)]
    self:blastAt(body.x, body.y)
end

function ManyBodies:shake()
    self.bin:startShake()
    self.camera:shake(0.6, 1, 0)
end

-- Fits the bin into the play area until the player zooms, and keeps the zoom between that fit and a few times closer.
function ManyBodies:frameView(stage)
    local camera = self.camera
    local fit = math.min(stage.width / self.binBounds.width, stage.height / self.binBounds.height)
    camera.minZoom = fit
    camera.maxZoom = fit * ManyBodies.maximumZoom
    if not self.zoomed then
        local center = self.binBounds:center()
        camera.zoom = {fit, fit}
        camera:snapTo(center.x, center.y)
    end
end

function ManyBodies:zoomAt(factor, x, y)
    self.zoomed = true
    self.camera:zoomAt(factor, x, y)
    self.camera:clampToLimits()
end

-- Taps and clicks on the bin set off blasts, the wheel and pinches zoom at the pointer, and the zoom action zooms at the middle of the play area.
function ManyBodies:readPointer(stage, dt)
    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'tap' and stage:contains({gesture.x, gesture.y}) and not ui.usingPointer() then
            self:blastAt(self:toStage(gesture.x, gesture.y))
        elseif gesture.type == 'pinch' then
            self:zoomAt(gesture.scale / self.pinchScale, gesture.x, gesture.y)
            self.pinchScale = gesture.scale
        end
    end
    if #input.touches() < 2 then
        self.pinchScale = 1
    end
    local zoom = input.value('zoom')
    if zoom ~= 0 then
        local center = stage:center()
        self:zoomAt(math.exp(zoom * ManyBodies.zoomSpeed * dt), center.x, center.y)
    end
end

function ManyBodies:zoomWithWheel(event)
    if self.stage and not ui.usingPointer() then
        local x, y = input.mousePosition()
        if self.stage:contains({x, y}) then
            self:zoomAt(event.scrollY > 0 and 1.15 or 1 / 1.15, x, y)
        end
    end
end

function ManyBodies:fixedUpdate(step)
    self.bin:spawnRows()
    self.bin:step(step)
    self.hitCount = self.hitCount + self.bin.world:readHits(self.hits)
    self.stepTotal = self.stepTotal + self.bin.world:stats().stepMilliseconds
    self.steps = self.steps + 1
end

function ManyBodies:update(dt)
    ManyBodies.super.update(self, dt)
    local stage = self.stage
    if not stage then
        return
    end
    self:frameView(stage)
    self:readPointer(stage, dt)
    if input.pressed('more') then
        self.bin:pour(ManyBodies.step)
    end
    if input.pressed('fewer') then
        self.bin:remove(ManyBodies.step)
    end
    if input.pressed('blast') then
        self:blastPile()
    end
    if input.pressed('shake') then
        self:shake()
    end

    self.bin:sync()
    self.hitSeconds = self.hitSeconds + dt
    self.sweep = self.sweep + dt
    if self.sweep >= ManyBodies.sweepInterval then
        self.sweep = 0
        self.bin:removeEscaped()
    end
    for index = #self.blasts, 1, -1 do
        local blast = self.blasts[index]
        blast.age = blast.age + dt
        if blast.age >= ManyBodies.blastTime then
            table.remove(self.blasts, index)
        end
    end
    self.camera:update(dt)

    if self.readout:update(dt) then
        local stats = self.bin.world:stats()
        local step = self.steps > 0 and self.stepTotal / self.steps or 0
        local readout = self.readout
        readout:show('toys', Readout.count(self.bin:count()))
        readout:show('awake', Readout.count(stats.activeBodies))
        readout:show('contacts', Readout.count(stats.contacts))
        readout:show('hits', Readout.count(self.hitCount / self.hitSeconds))
        readout:show('stepTime', Readout.milliseconds(step))
        readout:show('waiting', Readout.count(self.bin.pending))
        self.stepTotal, self.steps = 0, 0
        self.hitCount, self.hitSeconds = 0, 0
        self:status(string.format('%s toys, %s of them awake, stepped in %.2f ms, at %.0f frames per second.', Readout.count(self.bin:count()), Readout.count(stats.activeBodies), step, readout.stats.frame.fps))
    end
end

function ManyBodies:draw(area)
    self.room:draw(self.camera, {layer = 0})
    local place = self.bin.bin:renderTransform()
    graphics2d.drawRect({place.x - ToyBin.width / 2, place.y - ToyBin.height, ToyBin.width, ToyBin.height}, ManyBodies.insideColor, {layer = 1})
    self.bin:draw(self.planks)

    local chuteWidth, chuteHeight = ManyBodies.chuteSize[1], ManyBodies.chuteSize[2]
    for _, chute in ipairs(ToyBin.chutes) do
        graphics2d.draw(self.atlas, chute + x, y - ToyBin.height - ToyBin.plank + 12, {source = ManyBodies.chuteSource, width = chuteWidth, height = chuteHeight, pivotX = 0.5, pivotY = 1, layer = 4})
    end
    for _, blast in ipairs(self.blasts) do
        local progress = blast.age / ManyBodies.blastTime
        local radius = ToyBin.blast.radius * (0.25 + 0.75 * progress)
        graphics2d.drawCircle(blast.x, blast.y, radius * 0.6, m.color(1, 0.8, 0.4, 0.8 * (1 - progress)), {layer = 5, blend = 'additive'})
        graphics2d.drawRing(blast.x, blast.y, radius, 24 * (1 - progress) + 4, m.color(1, 0.95, 0.8, 0.9 * (1 - progress)), {layer = 5, blend = 'additive'})
    end
end

return ManyBodies
