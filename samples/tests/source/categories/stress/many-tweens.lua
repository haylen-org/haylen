-- Many tweens: up to twenty thousand painted stars, each moved and turned by a tween of its own that the engine runs in C++, so the Lua cost is only drawing them.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local ManyTweens = haylen.class('ManyTweens', Test)

ManyTweens.code = [[
for index = 1, count do
    local sprite = graphics2d.newSprite(star, {x = x, y = y, width = 18, height = 18, color = colors[index % 6 + 1]})
    tween.to(sprite, 1 + math.random() * 2, {x = tx, y = ty, rotation = math.pi}, {loopMode = 'pingPong', repeatCount = -1, delay = math.random()})
end]]

ManyTweens.counts = {{id = '1000', text = '1,000 sprites'}, {id = '5000', text = '5,000 sprites'}, {id = '10000', text = '10,000 sprites'}, {id = '20000', text = '20,000 sprites'}}
ManyTweens.start = 5000
ManyTweens.colors = {'#FFFFC93C', '#FF2F86F6', '#FF2FB3C4', '#FF7BC74D', '#FFF0473E', '#FFC9A0FF'}
ManyTweens.size = 18
-- The tag of the tweens of the stars, which a new count cancels together.
ManyTweens.tag = 'stars'

function ManyTweens:enter()
    self.count = ManyTweens.start
    self.sprites = {}
    self.star = assets.texture('interface/themes/fantasy/icons/star.png', {filter = 'linear', mipmaps = true})
    self.readout = Readout(self, {
        {id = 'sprites', label = 'Sprites'},
        {id = 'tweens', label = 'Tweens'},
    })
    self:frame{
        hint = 'Each star has one tween that the engine runs in C++, so the Lua cost is only drawing. Pick how many stars fly.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.formField{label = 'Sprites', ui.stepper{id = 'count', items = ManyTweens.counts, selected = tostring(ManyTweens.start), onChange = function(event)
                self:build(tonumber(event.selected))
            end}},
        },
        focus = 'count',
    }
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: every count of the stepper.
function ManyTweens:tourSteps()
    local steps = {}
    for index, item in ipairs(ManyTweens.counts) do
        steps[index] = function()
            self:build(tonumber(item.id))
            self.gui:set('count', {selected = item.id})
            return item.text
        end
    end
    return steps
end

function ManyTweens:resize(area)
    self:build(self.count)
end

-- Puts `count` stars at random places, each with a tween to another place and back that never ends.
function ManyTweens:build(count)
    tween.cancelTag(ManyTweens.tag)
    self.count = count
    self.sprites = {}
    local area, random = self.area, math.random
    local colors, size = ManyTweens.colors, ManyTweens.size
    for index = 1, count do
        local color = m.color(colors[index % #colors + 1])
        local sprite = graphics2d.newSprite(self.star, {x = random() * area.width, y = random() * area.height, width = size, height = size, color = color})
        self.sprites[index] = sprite
        tween.to(sprite, 1 + random() * 2, {x = random() * area.width, y = random() * area.height, rotation = math.pi}, {owner = self, tag = ManyTweens.tag, loopMode = 'pingPong', repeatCount = -1, delay = random(), ease = 'sineInOut'})
    end
end

function ManyTweens:update(dt)
    ManyTweens.super.update(self, dt)
    if self.readout:update(dt) then
        self.readout:show('sprites', Readout.count(#self.sprites))
        self.readout:show('tweens', Readout.count(tween.size()))
    end
end

function ManyTweens:draw(area)
    for _, sprite in ipairs(self.sprites) do
        sprite:draw()
    end
end

return ManyTweens
