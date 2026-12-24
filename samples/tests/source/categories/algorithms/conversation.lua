-- Conversation: a smith who greets once and then in variants, sells swords while the gold lasts, tells a rumor only once, hands commands to the test and saves the walk to resume it. The talk asks a function of the test for the coal in the bag, which decides one of its choices, and a step of the test lights the forge behind the smith.
local assets = require('haylen.assets')
local conversation = require('haylen.conversation')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Conversation = haylen.class('Conversation', Test)

Conversation.code = [[
-- {"text": "Here is coal for the fire.", "if": "bag.count('coal') > 0 and not lit", "next": "fire"}   {"forge.light": true}
conversation.addFunction('bag.count', function(item) return bag[item] or 0 end, {owner = self})
conversation.addStepType('forge.light', function(lit) light(lit) return {lit = lit, price = lit and 5 or 10} end, {owner = self})
local state = assets.load('algorithms/smith.conversation'):start('greeting', {seed = 7})
if #state.choices > 0 then state:choose(1) else state:advance() end  -- The line shows in `state.line`.
bag.coal = 1 state:refreshChoices()  -- The choices on offer follow the bag.
state:on('command', function(name, arguments) log.info('The command "' .. name .. '" ran.') end, {owner = self})
state = talk:restore(state:save())  -- Resumes where the walk stood.]]

Conversation.choiceCount = 4
-- The most coal that the bag holds.
Conversation.coal = 3

-- The picture of the forge, twice as large as it shows, and the price of a sword from a cold and from a burning forge.
Conversation.picture = '@forge'
Conversation.pictureSize = {720, 368}
Conversation.prices = {cold = 10, burning = 5}
-- What each command of the smith does, told in the log of what happened.
Conversation.commands = {
    wave = function(arguments) return string.format('makes the smith wave his %s hand', arguments.hand) end,
    giveItem = function(arguments) return string.format('hands you a %s', arguments.item) end,
}

function Conversation:enter()
    self.lines = {}
    self.bag = {coal = 0}
    self.forge = {glow = 0}
    self.time = 0
    conversation.addFunction('bag.count', function(item) return self.bag[item] or 0 end, {owner = self})
    conversation.addStepType('forge.light', function(lit) return self:lightForge(lit) end, {owner = self})
    self.talk = assets.load('algorithms/smith.conversation')
    self.smith = assets.texture('algorithms/smith.png', {filter = 'linear'})
    self.target = graphics.newRenderTarget(Conversation.pictureSize[1], Conversation.pictureSize[2], {filter = 'linear'})
    self.pictureCamera = graphics2d.newCamera()
    self.pictureCamera.anchor = 'topLeft'
    ui.setImage(Conversation.picture, self.target)
    local choices = {}
    for index = 1, Conversation.choiceCount do
        choices[index] = ui.button{id = 'choice' .. index, text = '', align = 'stretch', onClick = function() self:choose(index) end}
    end
    self:frame{
        hint = 'Talk to the smith: continue, buy swords while the gold lasts, ask once for news, or save and resume the conversation. Put coal into your bag, and a choice comes up that lights the forge.',
        code = Conversation.code,
        content = {ui.row{wrap = true, grow = 1, gap = 24, alignItems = 'stretch',
            ui.card{grow = 3, minWidth = 520, gap = 20, align = 'start',
                ui.row{gap = 24, alignItems = 'start',
                    ui.image{image = Conversation.picture, width = Conversation.pictureSize[1] / 2, height = Conversation.pictureSize[2] / 2, radius = 24},
                    ui.column{grow = 1, gap = 10,
                        ui.row{gap = 12, alignItems = 'center',
                            ui.label{id = 'speaker', text = '', font = 'heading', grow = 1},
                            ui.badge{id = 'gold', text = '', tone = 'warning'},
                            ui.badge{id = 'swords', text = '', tone = 'accent'},
                        },
                        ui.label{id = 'line', text = ''},
                        ui.label{id = 'where', text = '', color = 'textMuted', font = 'caption'},
                    },
                },
                ui.button{id = 'continue', text = 'Continue', align = 'stretch', variant = 'primary', onClick = function() self:advance() end},
                ui.grid{columns = 2, gap = 8, align = 'stretch', children = choices},
                ui.divider{},
                ui.row{wrap = true, gap = 12,
                    ui.button{id = 'save', text = 'Save', onClick = function() self.saved = self.state:save() self:note('Saved the conversation in the node "' .. self.state.node .. '".') end},
                    ui.button{id = 'resume', text = 'Resume', onClick = function() self:resume() end},
                    ui.button{id = 'restart', text = 'Start again', onClick = function() self:begin() end},
                },
            },
            ui.card{grow = 2, minWidth = 360, gap = 12,
                ui.sectionTitle{text = 'Your bag'},
                ui.formField{label = 'Coal', ui.stepper{id = 'coal', value = 0, min = 0, max = Conversation.coal, onChange = function(event) self:fillBag(event.value) end}},
                ui.label{id = 'why', text = '', color = 'textMuted', font = 'caption'},
                ui.sectionTitle{text = 'What happened'},
                ui.scroll{grow = 1, height = 0, ui.label{id = 'log', text = '', color = 'textMuted'}},
            },
        }},
    }
    self:begin()
    self:advance()
    self:choose(1)
end

function Conversation:exit()
    ui.removeImage(Conversation.picture)
    Conversation.super.exit(self)
end

function Conversation:begin()
    self:walk(self.talk:start('greeting', {seed = 7}))
end

-- The step `forge.light` of the talk: a piece of coal from the bag lights the forge, and the step answers the variables that it sets.
function Conversation:lightForge(lit)
    if lit then
        self.bag.coal = self.bag.coal - 1
        self:set('coal', {value = self.bag.coal})
    end
    self:note(lit and 'The step "forge.light" took a coal and lit the forge.' or 'The step "forge.light" put the forge out.')
    return {lit = lit, price = lit and Conversation.prices.burning or Conversation.prices.cold}
end

-- The bag changes while the smith waits for an answer, so the walk asks the conditions of its choices again.
function Conversation:fillBag(coal)
    self.bag.coal = coal
    self.state:refreshChoices()
    self:show()
end

-- Follows a walk that started or that a save brought back, and tells what its commands do.
function Conversation:walk(state)
    self.state = state
    state:on('command', function(name, arguments)
        local describe = Conversation.commands[name]
        self:note(describe and string.format('The command "%s" %s.', name, describe(arguments)) or string.format('The command "%s" ran.', name))
    end, {owner = self})
    self:show()
end

function Conversation:resume()
    if not self.saved then
        self:note('Nothing is saved yet.')
        return
    end
    self:walk(self.talk:restore(self.saved))
    self:note('Resumed in the node "' .. self.state.node .. '".')
end

function Conversation:advance()
    if #self.state.choices > 0 or self.state.finished then
        return
    end
    self.state:advance()
    self:show()
end

function Conversation:choose(index)
    if index > #self.state.choices then
        return
    end
    self:note('You chose: ' .. self.state.choices[index].text)
    self.state:choose(index)
    self:show()
end

function Conversation:show()
    local line = self.state.line
    local variables = self.state.variables
    self:set('speaker', {text = self.state.finished and 'The conversation ended' or line and line.speaker or 'Smith'})
    self:set('line', {text = line and line.text or 'The smith waits for you to say something.'})
    self:set('gold', {text = string.format('Gold %d', variables.gold)})
    self:set('swords', {text = string.format('Swords %d', variables.swords)})
    local where = self.state.finished and 'The walk has ended, so start it again or resume a saved walk.' or string.format('The walk stands in the node "%s", and the smith %s.', self.state.node, variables.metSmith and 'knows you' or 'meets you for the first time')
    self:set('where', {text = where})
    self:showForge(variables.lit)
    local choices = self.state.choices
    self:set('continue', {visible = #choices == 0 and not self.state.finished})
    for index = 1, Conversation.choiceCount do
        self:set('choice' .. index, {visible = choices[index] ~= nil, text = choices[index] and choices[index].text or ''})
    end
end

-- The forge follows the walk, also one that starts again or that a save brought back, and the line under the bag says what the function of the test answers.
function Conversation:showForge(lit)
    if self.lit ~= lit then
        self.lit = lit
        tween.to(self.forge, 0.6, {glow = lit and 1 or 0}, {ease = 'quadOut', owner = self, overwrite = true})
    end
    local coal = self.bag.coal
    local reason = lit and 'and the forge burns, so no choice offers any' or coal > 0 and 'so a choice offers it to the smith' or 'so no choice offers any'
    self:set('why', {text = string.format('The function "bag.count" answers %d, %s.', coal, reason)})
end

function Conversation:update(dt)
    Conversation.super.update(self, dt)
    self.time = self.time + dt
end

-- Paints the smith in front of his forge into the picture, dark while it is cold and warm while it burns.
function Conversation:render()
    Conversation.super.render(self)
    local width, height, glow = Conversation.pictureSize[1], Conversation.pictureSize[2], self.forge.glow
    local ink = '#FF1E1B33'
    graphics2d.beginTarget(self.target, self.pictureCamera, {clear = m.color('#FF2B2A3D'):lerp(m.color('#FF5A3A34'), glow)})
    for row = 0, 5 do
        for column = -1, 7 do
            graphics2d.drawShape({column * 104 + row % 2 * 52 + 4, row * 64 + 4, 96, 56}, {radius = 10, color = m.color('#FF34334A'):lerp(m.color('#FF6D4638'), glow)})
        end
    end

    graphics2d.drawShape({46, 60, 300, height}, {radius = {150, 150, 0, 0}, color = m.color('#FF5B5A70'):lerp(m.color('#FF9A7468'), glow), borderWidth = 6, borderColor = ink, layer = 1})
    graphics2d.drawShape({92, 112, 208, height}, {radius = {104, 104, 0, 0}, color = m.color('#FF14131F'):lerp(m.color('#FF4A1A10'), glow), borderWidth = 6, borderColor = ink, layer = 2})
    self:drawFire(196, height - 34, glow)
    for index = 0, 5 do
        graphics2d.drawShape({104 + index * 30, height - 52 + index % 2 * 8, 40, 34}, {radius = 14, color = m.color('#FF2A2938'):lerp(m.color(index % 2 == 0 and '#FFE8562A' or '#FF9A2F1E'), glow), borderWidth = 4, borderColor = ink, layer = 6})
    end

    graphics2d.draw(self.smith, width - 190, height, {width = 350, height = 350, pivotY = 1, color = m.color('#FF8A8CAE'):lerp(m.color('#FFFFFFFF'), glow), layer = 7})
    graphics2d.drawShape({-60, -40, 512, 480}, {kind = 'ellipse', color = m.color('#FFFF8A3C'):withAlpha(0.32 * glow), softness = 200, blend = 'additive', layer = 8})
end

-- The flames, tongues of three colors that flicker each at its own pace and grow with the glow.
function Conversation:drawFire(x, y, glow)
    if glow <= 0 then
        return
    end
    for layer, flame in ipairs({{color = '#FFF0473E', size = 1}, {color = '#FFF2872F', size = 0.72}, {color = '#FFFFD25A', size = 0.44}}) do
        for tongue = -1, 1 do
            local flicker = 1 + 0.14 * math.sin(self.time * (9 + tongue * 2.3) + layer * 1.7 + tongue)
            local tall = (tongue == 0 and 190 or 130) * flame.size * flicker * glow
            local wide = 84 * flame.size
            graphics2d.drawShape({x + tongue * 46 - wide / 2, y - tall, wide, tall + 24}, {radius = {wide / 2, wide / 2, wide / 3, wide / 3}, color = flame.color, layer = 2 + layer})
        end
    end
end

function Conversation:note(line)
    table.insert(self.lines, 1, line)
    self.lines[13] = nil
    self:set('log', {text = table.concat(self.lines, '\n')})
end

return Conversation
