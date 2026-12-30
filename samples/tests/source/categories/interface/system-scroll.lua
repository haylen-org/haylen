-- A list of the GUI beside a list of the system, a table of UIKit or a `RecyclerView` of Android that the plugin "native-demo" adds, with the same height, so a person flicks both and compares them. A line under each list tells how far the last flick moved it in heights of the list and how fast it went over the later part of that way.
local datetime = require('datetime')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

-- The way of the list with one flick, from the place where it stood as the finger landed. The drag counts along, since a quick flick may land, move and lift within one frame, where nobody sees the list between its drag and its fling.
local Fling = haylen.class('Fling')

-- The parts of the way whose times tell the pace of a fling. The way between them depends on no frame in which the finger lifted, and the last pixels crawl for as long as each system lets them.
Fling.from = 0.5
Fling.to = 0.9

function Fling:init(offset)
    self.start = offset
    self.time = 0
    self.samples = {{time = 0, way = 0}}
end

-- A list that stands still keeps one sample, however long it rests.
function Fling:add(offset, dt)
    self.time = self.time + dt
    local last, way = self.samples[#self.samples], math.abs(offset - self.start)
    if way == last.way then
        last.time = self.time
    else
        self.samples[#self.samples + 1] = {time = self.time, way = way}
    end
end

-- The time at which the list reached a way, on the line between the two samples around it, since a slow device shows few frames of a fling.
function Fling:reach(way)
    for index = 2, #self.samples do
        local before, after = self.samples[index - 1], self.samples[index]
        if after.way >= way then
            return before.time + (after.time - before.time) * (way - before.way) / (after.way - before.way)
        end
    end
end

-- The distance in units and the seconds that the list took from the first part of it to the second.
function Fling:measure()
    local distance = self.samples[#self.samples].way
    return distance, distance > 0 and self:reach(distance * Fling.to) - self:reach(distance * Fling.from) or 0
end

local SystemScroll = haylen.class('SystemScroll', Test)

SystemScroll.code = [[
ui.collection{id = 'rows', scrollPhysics = 'auto', items = rows, types = types}  -- Flings like the lists of the system.
ui.nativeView{plugin = 'native-demo', view = 'rows', interaction = 'nativeFirst', params = {textColor = '#FFFFFFFF'}}  -- The list of the system itself.
print(gui:collection('rows').scrollOffset)  -- Where the list stands in this frame.]]

function SystemScroll.rows()
    local rows = {}
    for index = 1, 400 do
        rows[index] = {id = 'row-' .. index, name = 'Haylen voyage ' .. index}
    end
    return rows
end

function SystemScroll:enter()
    self:frame{
        hint = 'Flick both lists with the same movement of the finger and compare how far and how fast they go.',
        code = SystemScroll.code,
        fixed = true,
        content = {layout.sideBySide{
            layout.section('Scroll of the GUI', {
                grow = 1, align = 'stretch',
                ui.collection{id = 'rows', grow = 1, height = 0, scrollPhysics = 'auto', onScrollEnd = function() self:rested() end,
                    types = {row = {template = ui.panel{padding = {8, 12}, ui.label{part = 'name', bind = {text = 'name'}}}}}},
                ui.label{id = 'guiFling', text = 'The list of the GUI waits for a flick.', color = 'accentText'},
            }),
            layout.section('Scroll of the system', {
                grow = 1, align = 'stretch',
                ui.nativeView{id = 'system', plugin = 'native-demo', view = 'rows', interaction = 'nativeFirst', grow = 1, height = 0,
                    params = {textColor = ui.themeColor('text'):toHex()},
                    onFail = function(event) self:set('systemFling', {text = event.message}) end,
                    onNativeEvent = function(event) self:heardSystem(event) end,
                    ui.column{grow = 1, align = 'center', justify = 'center', ui.label{text = 'Waiting for the view', color = 'textMuted'}},
                },
                ui.label{id = 'systemFling', text = 'The list of the system waits for a flick.', color = 'accentText'},
            }),
        }, ui.label{id = 'pause', text = 'The app plays on while the system scrolls.', color = 'textMuted'}},
    }
    self.frameTime, self.longestPause = datetime.now():millis(), 0
    self.list = self.gui:collection('rows')
    self.list:setItems(SystemScroll.rows())

    input.on('touchBegan', function() self.fling, self.lifted = Fling(self.list.scrollOffset), false end, {owner = self})
    input.on('touchEnded', function() self.lifted = true end, {owner = self})
end

-- Follows the list of the GUI from the frame in which the finger lands until it rests.
function SystemScroll:update(dt)
    SystemScroll.super.update(self, dt)
    if self.fling then
        self.fling:add(self.list.scrollOffset, haylen.unscaledDelta())
    end

    local time = datetime.now():millis()
    self.longestPause = math.max(self.longestPause, (time - self.frameTime) / 1000)
    self.frameTime = time
end

function SystemScroll:rested()
    if not self.fling or not self.lifted then
        return
    end
    self.fling:add(self.list.scrollOffset, 0)
    local distance, seconds = self.fling:measure()
    self.fling = nil
    self:set('guiFling', {text = SystemScroll.describe('GUI', distance / self.list.viewportLength, seconds)})
end

function SystemScroll:heardSystem(event)
    if event.kind == 'rested' then
        self:set('systemFling', {text = SystemScroll.describe('system', event.data.heights, event.data.seconds)})
        self:set('pause', {text = string.format('The app paused for %.2f seconds at most while the system scrolled.', self.longestPause)})
        self.longestPause = 0
    end
end

function SystemScroll.describe(owner, heights, seconds)
    return string.format('The list of the %s flung %.2f heights and went from half to nine tenths of them in %.2f seconds.', owner, heights, seconds)
end

return SystemScroll
