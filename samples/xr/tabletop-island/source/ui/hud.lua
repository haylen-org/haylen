-- The interface over the island on a flat screen: who lives here in the corner, the bar with the five tools at the bottom, one line that names a thing to try and the ways into a headset and onto the table of the person.
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local xr = require('haylen.xr')

local Residents = require('life.residents')
local Style = require('style')

local Hud = haylen.class('Hud')

Hud.tools = {
    {id = 'raise', text = 'Raise', hint = 'Press and hold to raise the land'},
    {id = 'rain', text = 'Rain', hint = 'Press and hold where it should rain'},
    {id = 'plant', text = 'Plant', hint = 'Press to drop seeds on land or in water'},
    {id = 'lower', text = 'Lower', hint = 'Press and hold to dig a bay'},
    {id = 'time', text = 'Time', hint = 'Press and hold to move the sun'},
}

-- What each kind asks for, which its picture tells.
Hud.wishes = {
    crab = 'Crabs like a sandy beach',
    sheep = 'Sheep like a wide green meadow',
    gull = 'Gulls come where trees grow',
    duck = 'Ducks look for a pond of rain water',
    cottage = 'People build where trees and a pond are near',
    whale = 'The whale needs wide deep sea',
}

-- What the picture of a kind that lives here says.
Hud.greetings = {
    crab = 'A crab climbed onto the beach',
    sheep = 'A sheep is coming down on its balloon',
    gull = 'Gulls circle over the trees',
    duck = 'A family of ducks found the pond',
    cottage = 'Someone built a cottage',
    whale = 'A whale swims around the island',
}

-- The height under which a wide screen is low, and the width of the bar, in units of the UI.
Hud.low = 480
Hud.barWidth = 500

-- The set `met` holds the kinds that live here already, and `sound` is what the button in the corner turns on and off.
function Hud:init(owner, features, met, sound)
    self.owner, self.features, self.met, self.sound = owner, features, met, sound
    self.tool = 'raise'
    self.tried, self.ways = {}, {}
    self:fit()
    self:offer('vr', 'immersiveVr')
    self:offer('ar', 'immersiveAr')
    events.on('residentMet', function(event) self:welcome(event.name) end, {owner = owner})
end

-- Builds the interface for the shape of the screen: a bar under the island, or a column beside it on a screen too low for both, such as a phone on its side.
function Hud:fit()
    local visible = viewport.visibleRect()
    local isLow = visible.height < Hud.low and visible.width > visible.height
    if isLow == self.isLow then
        return
    end
    self.isLow = isLow
    if self.gui then
        self.gui:close()
    end
    self.gui = ui.mount(isLow and self:lowFrame() or self:frame(), {owner = self.owner, placement = 'screen', sharedFocus = true})
    for name in pairs(self.met) do
        self:show(name)
    end
    for id, shown in pairs(self.ways) do
        self.gui:set(id, {visible = shown})
    end
    self:pick(self.tool)
    self:showSound()
end

-- The parts that both shapes show, each on its own.
function Hud:parts()
    local tools, faces = {}, {}
    for _, tool in ipairs(Hud.tools) do
        tools[#tools + 1] = ui.button{id = tool.id, text = tool.text, icon = 'ui/' .. tool.id .. '.png', iconColor = false, iconPlacement = 'top', variant = 'toolbar', grow = 1, align = 'stretch', onClick = function() self:pick(tool.id) end}
    end
    for _, name in ipairs(Residents.names) do
        faces[#faces + 1] = ui.button{id = 'face-' .. name, icon = 'ui/' .. name .. '.png', iconColor = false, variant = 'icon', style = {opacity = 0.35}, accessibilityLabel = Hud.wishes[name], onClick = function() self:say(self.met[name] and Hud.greetings[name] or Hud.wishes[name]) end}
    end
    local space = Style.space
    return {
        stage = ui.playArea{id = 'stage', anchor = 'stretch', anchorTo = 'screen', autofocus = true, accessibilityLabel = 'The island on its table. Press the land to use the tool, and drag beside it to turn the table.'},
        faces = ui.row{anchor = 'topLeft', margin = space.s, ui.card{id = 'faces', ui.row{gap = space.xs, children = faces}}},
        sound = ui.button{id = 'sound', iconColor = false, onClick = function() self:toggleSound() end},
        hint = ui.card{id = 'hint-card', ui.label{id = 'hint', text = '', textAlign = 'center'}},
        ways = ui.row{gap = space.s, justify = 'center', self:wayIn('vr', 'immersiveVr', 'Enter in VR'), self:wayIn('ar', 'immersiveAr', 'Put it on my table')},
        tools = tools,
    }
end

function Hud:frame()
    local space, parts = Style.space, self:parts()
    return ui.stack{align = 'stretch',
        parts.stage,
        parts.faces,
        ui.row{anchor = 'topRight', margin = space.s, parts.sound},
        ui.column{anchor = 'stretchBottom', margin = space.s, gap = space.s, alignItems = 'center',
            parts.hint,
            parts.ways,
            ui.card{id = 'bar', width = Hud.barWidth, ui.row{gap = space.xs, children = parts.tools}},
        },
    }
end

function Hud:lowFrame()
    local space, parts = Style.space, self:parts()
    return ui.stack{align = 'stretch',
        parts.stage,
        parts.faces,
        ui.row{anchor = 'bottomLeft', margin = space.s, gap = space.s, alignItems = 'center', parts.sound, parts.ways},
        ui.row{anchor = 'bottom', margin = space.s, parts.hint},
        ui.column{anchor = 'right', margin = space.s, ui.card{id = 'bar', ui.column{gap = 0, children = parts.tools}}},
    }
end

function Hud:wayIn(id, mode, text)
    return ui.xrButton{id = id, mode = mode, space = 'localFloor', optional = self.features, text = text, exitText = 'Back to the screen', variant = 'primary', visible = false, onFail = function(event)
        ui.showMessage{text = event.message, tone = 'warning', indicator = 'icon', owner = self.owner}
    end}
end

-- Shows the way into a mode only where a runtime opens it or asks the person first.
function Hud:offer(id, mode)
    haylen.spawn(function()
        local support = xr.sessionSupportAsync(mode, {owner = self.owner}):await()
        self.ways[id] = support.state == 'granted' or support.state == 'prompt'
        self.gui:set(id, {visible = self.ways[id]})
    end, {owner = self.owner})
end

-- Takes a tool, whose hint shows until the person used it once.
function Hud:pick(id)
    self.tool = id
    for _, tool in ipairs(Hud.tools) do
        self.gui:set(tool.id, {checked = tool.id == id})
        if tool.id == id then
            self:say(not self.tried[id] and tool.hint or nil)
        end
    end
end

-- Goes to the tool some places to the right in the bar, which wraps at both ends.
function Hud:step(places)
    for index, tool in ipairs(Hud.tools) do
        if tool.id == self.tool then
            self:pick(Hud.tools[(index - 1 + places) % #Hud.tools + 1].id)
            return
        end
    end
end

-- Remembers that the person did what a tool does, and names a tool that they did not try yet.
function Hud:done(id)
    if self.tried[id] then
        return
    end
    self.tried[id] = true
    for _, tool in ipairs(Hud.tools) do
        if not self.tried[tool.id] then
            self:say(tool.id == self.tool and tool.hint or string.format('Now pick %s', tool.text))
            return
        end
    end
    self:say(nil)
end

-- Shows on the button whether the island sounds.
function Hud:showSound()
    local isOn = self.sound.isOn()
    self.gui:set('sound', {icon = isOn and 'ui/sound.png' or 'ui/sound-off.png', accessibilityLabel = isOn and 'Turn the sound off' or 'Turn the sound on'})
end

function Hud:toggleSound()
    self.sound:choose(not self.sound.isOn())
    self:showSound()
end

-- Shows a line over the bar, or none for nil.
function Hud:say(text)
    self.gui:set('hint-card', {visible = text ~= nil})
    if text then
        self.gui:set('hint', {text = text})
    end
end

-- Shows the picture of a kind that lives here in its full colors.
function Hud:show(name)
    self.gui:set('face-' .. name, {style = {opacity = 1}, accessibilityLabel = Hud.greetings[name]})
end

function Hud:welcome(name)
    self:show(name)
    ui.showMessage{text = Hud.greetings[name], icon = 'ui/' .. name .. '.png', position = 'top', owner = self.owner}
end

return Hud
