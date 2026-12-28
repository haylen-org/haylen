-- What every page shares: a scroll over its content and the readings, which change a node only when what it shows changed.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local LoadBar = require('kinds.load-bar')
local Style = require('style')
local Text = require('text')

local HomeScreen = haylen.class('HomeScreen', ui.Screen)

function HomeScreen:init(home)
    self.home = home
    self.shown = {}
end

function HomeScreen:build()
    return ui.scroll{fill = true, align = 'stretch', self:content()}
end

-- Sets one property of a node when its value differs from the one it shows.
function HomeScreen:show(id, value, property)
    property = property or 'text'
    local key = id .. '.' .. property
    if self.shown[key] ~= value then
        self.shown[key] = value
        self.gui:set(id, {[property] = value})
    end
end

-- Whether the home changed since the page last asked, such as by a button, a scene or the watch.
function HomeScreen:homeChanged()
    local changed = self.revision ~= self.home.revision
    self.revision = self.home.revision
    return changed
end

-- Whether the readings may show another value: the home changed or a quarter of a second passed, so most frames build no text.
function HomeScreen:readingsMoved()
    local moment = math.floor(self.home.minute * 4)
    local moved = self.moment ~= moment or self.readRevision ~= self.home.revision
    self.moment, self.readRevision = moment, self.home.revision
    return moved
end

function HomeScreen:updateThermostat()
    local climate = self.home.climate
    self:show('dial', climate.mode, 'mode')
    self:show('dial', climate.target, 'target')
    self:show('dial', math.floor(climate.current * 20 + 0.5) / 20, 'current')
    self:show('mode', climate.mode, 'selected')
    self:show('climate-mode', Style.climate[climate.mode].text)
    self:show('target', Text.format('%.1f', climate.target, 0.1))
    self:show('indoor', Text.format('Indoor %.1f °C', climate.current, 0.1))
end

function HomeScreen:updateWeek(day)
    local home = self.home
    local tenth = 0.1
    for index = 1, Home.daysShown do
        self:show('week', math.floor(home.dailyEnergy[index] / tenth + 0.5) * tenth, 'value' .. index)
        self:show('week', index == Home.daysShown and 'Today' or home:usageDay(index), 'name' .. index)
        self:show('day-' .. index, (index == Home.daysShown and 'Today' or home:usageDay(index)) .. ' energy', 'accessibilityLabel')
        self:show('day-' .. index, index == day, 'checked')
        self:show('day-' .. index, Text.format('%.1f kilowatt-hours', home.dailyEnergy[index], tenth), 'accessibilityHint')
    end
    self:show('week', day, 'selected')
    self:show('week', math.floor(home:usualEnergy() / tenth + 0.5) * tenth, 'usual')
    self:show('week', math.floor(home:expectedEnergy() / tenth + 0.5) * tenth, 'expected')

    local today = day == Home.daysShown
    local percent = math.floor(home:energyDifference(day) * 100 + 0.5)
    local other = today and 'than usual by ' .. Text.clock(home.minute * 60) or 'than a usual day'
    self:show('energy-total', Text.format('%.1f', home.dailyEnergy[day], tenth))
    self:show('energy-day', today and 'kWh today so far' or 'kWh on ' .. Home.dayNames[home:usageDay(day)])
    self:show('energy-difference', percent == 0 and 'As much as usual' or string.format('%d%% %s %s', math.abs(percent), percent < 0 and 'less' or 'more', other))
    self:show('energy-difference', percent > 0 and 'warningText' or 'successText', 'color')
end

function HomeScreen:updateLoads()
    local home = self.home
    local lights, climate, laundry, speaker = home:devicePower()
    local loads = {climate = climate, laundry = laundry, lights = lights, other = Home.baseLoad + speaker}
    for _, part in ipairs(LoadBar.parts) do
        local watts = math.floor(loads[part.id] * 100 + 0.5) * 10
        self:show('loads', watts, part.id)
        self:show('load-' .. part.id, Text.format('%d W', watts, 10))
        self:show('load-' .. part.id, Text.format(part.text .. ', %d watts', watts, 10), 'accessibilityLabel')
    end
    self:show('load-total', Text.format('%.1f kW', home:consumption(), 0.1))
end

return HomeScreen
