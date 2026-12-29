-- A list of the GUI beside a list of the system, a scroll view of UIKit or a `RecyclerView` of Android that the plugin "native-demo" adds, with the same height, so a person flicks both and compares them. A line under each list tells how far the last flick moved it in heights of the list and how fast it covered most of that way once the finger lifted.
local datetime = require('datetime')
local haylen = require('haylen')
local input = require('haylen.input')
local json = require('json')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

-- The way of the list with one flick, from the place where it stood as the finger landed, and the time since the finger lifted. The drag counts along, since a quick flick may land, move and lift within one frame, where nobody sees the list between its drag and its fling.
local Fling = haylen.class('Fling')

-- The part of the way whose time tells the pace of a fling, since the last pixels crawl for as long as each system lets them.
Fling.part = 0.9

function Fling:init(offset)
    self.start = offset
    self.time = 0
    self.samples = {}
end

-- The first sample comes in the frame in which the finger lifted, so the time starts there.
function Fling:add(offset, dt)
    self.time = #self.samples > 0 and self.time + dt or 0
    self.samples[#self.samples + 1] = {time = self.time, offset = offset}
end

-- The distance in units and the seconds after the finger lifted in which the list covered nine tenths of it.
function Fling:measure()
    local distance = math.abs(self.samples[#self.samples].offset - self.start)
    for _, sample in ipairs(self.samples) do
        if math.abs(sample.offset - self.start) >= distance * Fling.part then
            return distance, sample.time
        end
    end
end

local SystemScroll = haylen.class('SystemScroll', Test)

SystemScroll.code = [[
ui.collection{id = 'rows', scrollPhysics = 'platform', items = rows, types = types}  -- Flings like the lists of the system.
ui.nativeView{plugin = 'native-demo', view = 'rows', interaction = 'nativeFirst'}  -- The list of the system itself.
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
                ui.collection{id = 'rows', grow = 1, height = 0, scrollPhysics = 'platform', onScrollEnd = function() self:rested() end,
                    types = {row = {template = ui.panel{padding = {8, 12}, ui.label{part = 'name', bind = {text = 'name'}}}}}},
                ui.label{id = 'guiFling', text = 'The list of the GUI waits for a flick.', color = 'accentText'},
            }),
            layout.section('Scroll of the system', {
                grow = 1, align = 'stretch',
                ui.nativeView{id = 'system', plugin = 'native-demo', view = 'rows', interaction = 'nativeFirst', grow = 1, height = 0,
                    onFailed = function(event) self:set('systemFling', {text = event.message}) end,
                    onNativeEvent = function(event) self:heardSystem(event) end,
                    ui.column{grow = 1, align = 'center', justify = 'center', ui.label{text = 'Waiting for the view', color = 'textMuted'}},
                },
                ui.label{id = 'systemFling', text = 'The list of the system waits for a flick.', color = 'accentText'},
                ui.label{id = 'pause', text = 'The app plays on while the system scrolls.', color = 'textMuted'},
            }),
        }},
    }
    self.frameTime, self.longestPause = datetime.now():millis(), 0
    self.list = self.gui:collection('rows')
    self.list:setItems(SystemScroll.rows())

    input.on('touchBegan', function() self.fling, self.lifted = Fling(self.list.scrollOffset), false end, {owner = self})
    input.on('touchEnded', function() self.lifted = true end, {owner = self})
end

-- Follows the list of the GUI from the frame in which the finger lifts until it rests.
function SystemScroll:update(dt)
    SystemScroll.super.update(self, dt)
    if self.fling and self.lifted then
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
        local fling = json.decode(event.data)
        self:set('systemFling', {text = SystemScroll.describe('system', fling.heights, fling.seconds)})
        self:set('pause', {text = string.format('The app paused for %.2f seconds at most while the system scrolled.', self.longestPause)})
        self.longestPause = 0
    end
end

function SystemScroll.describe(owner, heights, seconds)
    return string.format('The list of the %s flung %.2f heights, nine tenths of them in %.2f seconds.', owner, heights, seconds)
end

return SystemScroll
