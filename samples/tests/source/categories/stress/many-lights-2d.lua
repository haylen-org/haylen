-- Many 2D lights: up to two thousand colored lights that drift over the courtyard of the lighting tests. Every light is one quad in the light pass, so hundreds of them stay cheap, while each light with shadows adds a shadow map that the CPU casts.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local LightingTest = require('categories.lighting-2d.lighting-test')
local Readout = require('categories.stress.readout')
local Room = require('categories.lighting-2d.room')
local Tour = require('categories.stress.tour')

local ManyLights2D = haylen.class('ManyLights2D', LightingTest)

ManyLights2D.code = [[
for index, entry in ipairs(lights) do
    entry.light.x = left + width * bounce(time * entry.speedX + entry.phaseX)
    entry.light.castsShadows = index <= 16  -- Each casts a shadow map on the CPU.
    graphics2d.drawLight(entry.light)  -- One quad each in the light pass.
end
print(graphics2d.stats().lights, graphics2d.stats().shadows)]]

ManyLights2D.start = 256
ManyLights2D.step = 16
ManyLights2D.maximum = 2048
ManyLights2D.shadowed = 16

function ManyLights2D:init(entry)
    ManyLights2D.super.init(self, entry)
    self.room = Room()
    self.ambientLight = '#FF101218'
    self.count = ManyLights2D.start
    self.shadows = false
    self.lights = {}
    local random = m.random(3)
    for index = 1, ManyLights2D.maximum do
        self.lights[index] = {
            speedX = random:range(0.04, 0.16),
            speedY = random:range(0.04, 0.16),
            phaseX = random:nextFloat() * 2,
            phaseY = random:nextFloat() * 2,
            light = lighting2d.newLight({radius = random:range(50, 140), color = m.fromHsv(random:range(0, m.tau), 0.7, 1), intensity = 0.6}),
        }
    end
end

function ManyLights2D:enter()
    self.readout = Readout(self, {
        {id = 'drawnLights', label = 'Lights drawn'},
        {id = 'shadowMaps', label = 'Shadow maps'},
    })
    self:frame{
        hint = 'Raise the number of lights and give shadows to the first sixteen to see what they cost.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.formField{label = 'Lights', ui.slider{id = 'lights', min = ManyLights2D.step, max = ManyLights2D.maximum, step = ManyLights2D.step, value = self.count, showValue = true, decimals = 0, onChange = function(event)
                self.count = math.floor(event.value)
            end}},
            ui.toggle{id = 'shadows', text = 'Shadows on 16 lights', onChange = function(event)
                self.shadows = event.checked
            end},
        },
        focus = 'lights',
    }
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more and more lights, then the most of them with shadows and the least.
function ManyLights2D:tourSteps()
    local function load(count, shadows)
        return function()
            self.count, self.shadows = count, shadows
            self.gui:set('lights', {value = count})
            self.gui:set('shadows', {checked = shadows})
            return string.format('%s lights%s', Readout.count(count), shadows and ' with shadows on 16' or '')
        end
    end
    return {load(ManyLights2D.start, false), load(1024, false), load(ManyLights2D.maximum, false), load(ManyLights2D.maximum, true), load(ManyLights2D.step, true)}
end

-- Goes from 0 to 1 and back at a steady pace, so the lights cross the canvas evenly instead of lingering at its edges.
function ManyLights2D.bounce(value)
    return 1 - math.abs(value % 2 - 1)
end

function ManyLights2D:update(dt)
    ManyLights2D.super.update(self, dt)
    local time = haylen.elapsed()
    local area = self.camera:visibleBounds()
    local bounce = ManyLights2D.bounce
    for index = 1, self.count do
        local entry = self.lights[index]
        entry.light.x = area.x + area.width * bounce(time * entry.speedX + entry.phaseX)
        entry.light.y = area.y + area.height * bounce(time * entry.speedY + entry.phaseY)
        entry.light.castsShadows = self.shadows and index <= ManyLights2D.shadowed
    end

    if self.readout:update(dt) then
        local stats = graphics2d.stats()
        self.readout:show('drawnLights', Readout.count(stats.lights))
        self.readout:show('shadowMaps', Readout.count(stats.shadows))
    end
end

function ManyLights2D:draw(area)
    self.room:draw()
    for index = 1, self.count do
        graphics2d.drawLight(self.lights[index].light)
    end
end

return ManyLights2D
