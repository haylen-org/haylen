-- Busy interface: one dense screen of a made-up container port in operation, the way an operations dashboard looks. Live cards show metrics that change every frame, charts drawn with "haylen.graphics2d" sit next to the UI, recycled lists and grids hold up to a hundred thousand vessels and containers, a table follows the berths and a feed of events grows at the bottom of its list. The cards change through "gui:set" only when what they show changes, and the readout counts those changes each second next to the time the UI takes to lay out and draw, which the profiler measures in the scope "ui".
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local jobs = require('haylen.jobs')
local ui = require('haylen.ui')

local Charts = require('categories.stress.charts')
local Port = require('categories.stress.port')
local Readout = require('categories.stress.readout')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local BusyInterface = haylen.class('BusyInterface', Test)

BusyInterface.code = [[
if shown[id] ~= text then  -- A card changes only when what it shows changes.
    shown[id] = text
    gui:set(id, {text = text})
end
vessels:reload(changed)  -- Binds again only the rows in view.
feed:insert(#events + 1, {port:nextEvent()})
print(debug.frame().time, debug.stats().objects.UiCell.alive)]]

BusyInterface.cardCounts = {{id = '6', text = '6'}, {id = '12', text = '12'}, {id = '24', text = '24'}, {id = '48', text = '48'}}
BusyInterface.itemCounts = {{id = '1000', text = '1,000'}, {id = '10000', text = '10,000'}, {id = '100000', text = '100,000'}}
BusyInterface.rates = {{id = 'frame', text = 'Every frame'}, {id = 'tenth', text = 'Ten a second'}, {id = 'paused', text = 'Paused'}}
BusyInterface.rateNames = {frame = 'every frame', tenth = 'ten times a second', paused = 'not at all'}
BusyInterface.startCards = 12
BusyInterface.startItems = 10000
BusyInterface.tenth = 0.1
BusyInterface.historySize = 180
BusyInterface.feedSize = 300
BusyInterface.feedInterval = 0.3
BusyInterface.tableInterval = 0.25
BusyInterface.containerChanges = 4
BusyInterface.logoSize = 44
BusyInterface.iconSize = 24
-- The dashboard is dense and dark like an operations console, so its nodes take the colors, metrics and fonts of this style, while the frame of the test keeps the theme of the project.
BusyInterface.style = {
    colors = {
        panel = '#FF141B25', raised = '#FF1B2430', border = '#FF2A3646', borderStrong = '#FF3A4A60', text = '#FFE6ECF2', textMuted = '#FF8A9AAD',
        accent = '#FF3C9BE0', accentHover = '#FF57AEEB', accentStrong = '#FF2B7BBA', accentText = '#FF7FC0F0', accentBackground = '#333C9BE0', selection = '#403C9BE0',
        focus = '#FFE8A93A', success = '#FF35B37E', warning = '#FFE8A93A', danger = '#FFE5534B',
    },
    metrics = {
        controlHeight = 44, controlPaddingX = 14, controlPaddingY = 6, itemSpacing = 10, panelPadding = 14, panelRadius = 12, controlRadius = 8,
        listRowHeight = 38, progressHeight = 10, badgePaddingX = 10, badgePaddingY = 2, rowPadding = 10, iconSize = 24, cellRadius = 8,
    },
    fonts = {body = {size = 19}, caption = {size = 15}, button = {size = 19}, heading = {size = 24}, title = {size = 31}},
}
-- A sticky header paints the color of its card, so the rows that scroll under it never show through.
BusyInterface.headerStyle = {colors = {panel = '#FF1B2430'}}
BusyInterface.tableColumns = {{text = 'Berth', width = 64, align = 'center'}, {text = 'Vessel'}, {text = 'Done', width = 60, align = 'end'}, {text = 'State', width = 120}}
BusyInterface.actions = {actions = {
    {name = 'moreCards', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'axis:rightTrigger+'}},
    {name = 'fewerCards', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'axis:leftTrigger+'}},
    {name = 'rate', type = 'button', bindings = {'key:r', 'button:rightStick'}},
}}

function BusyInterface.chartNode(id, title, grow)
    return ui.column{id = id, grow = grow, align = 'stretch', padding = {14, 16, 0, 50}, ui.label{text = title, font = 'button', wrap = false}}
end

function BusyInterface.section(title, grow, child)
    return ui.card{grow = grow, align = 'stretch', gap = 8, ui.label{text = title, font = 'button'}, child}
end

function BusyInterface.metricCard(metric)
    local id = metric.id
    return ui.card{gap = 4,
        ui.row{gap = 8,
            ui.label{text = metric.title, font = 'caption', color = 'textMuted', grow = 1, wrap = false},
            ui.badge{id = id .. '-badge', text = 'Normal', tone = 'success'},
        },
        ui.label{id = id .. '-value', text = '0', font = 'heading', wrap = false},
        ui.label{text = metric.kind.unit, font = 'caption', color = 'textMuted', wrap = false},
        ui.progress{id = id .. '-bar', value = 0},
    }
end

-- The dashboard in the region of the test: a header with the logo, the alerts and the clock, a grid of live cards in a scroll, a row of three charts, and the vessels, the containers, the berths and the events.
function BusyInterface:dashboard()
    return ui.column{grow = 1, align = 'stretch', gap = 10, style = BusyInterface.style,
        ui.row{gap = 14, height = BusyInterface.logoSize,
            ui.column{id = 'logo', width = BusyInterface.logoSize, height = BusyInterface.logoSize},
            ui.column{gap = 0, grow = 1,
                ui.label{text = 'Port Operations', font = 'heading', wrap = false},
                ui.label{text = 'A shift at a made-up container port, live.', font = 'caption', color = 'textMuted', wrap = false},
            },
            ui.badge{id = 'alerts', text = 'No alerts', tone = 'success', solid = true},
            ui.label{id = 'clock', text = '06:00', font = 'heading'},
        },
        ui.scroll{id = 'cardScroll', height = 124, ui.grid{id = 'cards', columns = 6, gap = 10}},
        ui.row{gap = 12, height = 150, align = 'stretch',
            BusyInterface.chartNode('throughput', 'Crane moves per hour', 2),
            BusyInterface.chartNode('berthChart', 'Berths at work', 1.6),
            BusyInterface.chartNode('cranes', 'Share of the cranes', 1),
        },
        ui.row{gap = 12, grow = 1, align = 'stretch',
            BusyInterface.section('Vessels', 2.4, ui.collection{id = 'vessels', grow = 1, gap = 6, selection = 'single', types = {
                terminal = {template = ui.panel{padding = {4, 0}, style = BusyInterface.headerStyle, ui.label{part = 'title', bind = {text = 'title'}, font = 'button', color = 'accentText'}}, sticky = true, interactive = false},
                vessel = {template = ui.column{gap = 4,
                    ui.row{gap = 8, ui.label{part = 'name', bind = {text = 'name'}, grow = 1, wrap = false}, ui.badge{part = 'status', bind = {text = 'status', tone = 'tone'}}},
                    ui.row{gap = 8, ui.progress{part = 'progress', bind = {value = 'progress'}, grow = 1}, ui.label{part = 'eta', bind = {text = 'eta'}, font = 'caption', color = 'textMuted', wrap = false}},
                }},
            }, ui.busyIndicator{size = 40}}),
            BusyInterface.section('Containers', 2.6, ui.collection{id = 'containers', grow = 1, layout = 'grid', minCellSize = 130, cellAspect = 0.62, gap = 8, selection = 'multiple', types = {
                box = {template = ui.column{gap = 2, padding = 6,
                    ui.label{part = 'code', bind = {text = 'code'}, wrap = false},
                    ui.label{part = 'block', bind = {text = 'block'}, font = 'caption', color = 'textMuted', wrap = false},
                    ui.badge{part = 'status', bind = {text = 'status', tone = 'tone'}},
                }},
            }, ui.busyIndicator{size = 40}}),
            BusyInterface.section('Berths', 3.6, ui.scroll{grow = 1, height = 0, ui.table{id = 'berths', columns = BusyInterface.tableColumns, rows = self.port:stepBerths(0)}}),
            BusyInterface.section('Events', 2.4, ui.collection{id = 'feed', grow = 1, gap = 4, stickToEnd = true, scrollbar = true, types = {
                event = {template = ui.row{gap = 8,
                    ui.statusIndicator{part = 'line', bind = {text = 'text', tone = 'tone'}, grow = 1},
                    ui.label{part = 'time', bind = {text = 'time'}, font = 'caption', color = 'textMuted', wrap = false},
                }, interactive = false},
            }}),
        },
    }
end

function BusyInterface:enter()
    self.logo = assets.texture('stress/dashboard/logo.png', {filter = 'linear', mipmaps = true})
    self.icons = {
        throughput = assets.vectorImage('stress/dashboard/icon-moves.svg'),
        berthChart = assets.vectorImage('stress/dashboard/icon-berths.svg'),
        cranes = assets.vectorImage('stress/dashboard/icon-share.svg'),
    }
    self.port = Port.new(17)
    self.rate = 'frame'
    self.sinceTick = 0
    self.sinceTable = 0
    self.sinceEvent = 0
    self.changes = 0
    self.history = collections.newRingBuffer(BusyInterface.historySize)
    self.events = {}
    self.showCharts = true
    self.readout = Readout(self, {
        {id = 'changes', label = 'Changes per second'},
        {id = 'uiTime', label = 'UI layout and drawing'},
        {id = 'liveTime', label = 'Live values in Lua'},
        {id = 'items', label = 'Items in the lists'},
        {id = 'cells', label = 'Cells alive'},
        {id = 'memory', label = 'Script memory'},
    })
    self:frame{
        hint = 'Plus and minus or the triggers change the live cards, and R or a click of the right stick changes how often the values change. The arrows, a gamepad or a remote move between the controls, the lists and the table, and the wheel or a finger scroll the lists, as does the scroll bar of the event log.',
        content = {self:dashboard()},
        fixed = true,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'Live cards', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'cardCount', accessibilityLabel = 'Live cards', items = BusyInterface.cardCounts, selected = tostring(BusyInterface.startCards), onChange = function(event) self:showCards(tonumber(event.selected)) end},
            ui.label{text = 'Items in each list', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'itemCount', accessibilityLabel = 'Items in each list', items = BusyInterface.itemCounts, selected = tostring(BusyInterface.startItems), onChange = function(event) self:fillLists(tonumber(event.selected)) end},
            ui.label{text = 'Values change', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'changeRate', accessibilityLabel = 'Values change', items = BusyInterface.rates, selected = 'frame', onChange = function(event) self:setRate(event.selected) end},
            ui.toggle{id = 'charts', text = 'Charts', checked = true, onChange = function(event) self.showCharts = event.checked end},
        },
        focus = 'cardCount',
    }
    self:loadActions(BusyInterface.actions)
    self.vesselList = self.gui:collection('vessels')
    self.containerList = self.gui:collection('containers')
    self.feed = self.gui:collection('feed')
    self.feed:setItems(self.events)
    self:showCards(BusyInterface.startCards)
    self:fillLists(BusyInterface.startItems)
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

-- The steps of the tour of the automatic run: more and fewer cards, longer lists, every rate and the charts off.
function BusyInterface:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('%d cards, %s items in each list, values changing %s', #self.metrics, Readout.count(self.itemCount), BusyInterface.rateNames[self.rate])
        end
    end
    return {
        step(function() end),
        step(function() self:showCards(48) end),
        step(function() self:fillLists(100000) end),
        step(function() self:whenFilled(function() self.vesselList:scrollTo(math.max(1, self.vesselList.count // 2), {align = 'center', animated = false}) end) end),
        step(function() self:setRate('tenth') end),
        step(function() self:setRate('paused') end),
        step(function() self:setCharts(false) end),
        step(function() self:showCards(6) end),
        step(function() self:fillLists(1000) end),
    }
end

-- Changes a property of a node of the dashboard only when its value differs from the one it shows, counts the change and returns whether it made one.
function BusyInterface:change(id, key, value)
    if not self.readout:set(id, key, value) then
        return false
    end
    self.changes = self.changes + 1
    return true
end

-- Builds the grid of cards again with `count` metrics.
function BusyInterface:showCards(count)
    self.metrics = self.port:metrics(count)
    local cards = {}
    for index, metric in ipairs(self.metrics) do
        cards[index] = BusyInterface.metricCard(metric)
    end
    self.gui:replaceChildren('cards', cards)
    self.readout:forget()
    self.readout:set('cardCount', 'selected', tostring(count))
    self:showMetrics()
end

-- Builds the vessels and the containers of the lists in jobs, so even a hundred thousand of each never stalls a frame.
function BusyInterface:fillLists(count)
    self.itemCount = count
    self.readout:set('itemCount', 'selected', tostring(count))
    local generation = (self.listGeneration or 0) + 1
    self.listGeneration = generation
    haylen.spawn(function()
        local vessels, failure = jobs.spawn(function() return self.port:vessels(count) end, {owner = self}).promise:await()
        if not vessels then
            error(failure, 0)
        end
        local containers, problem = jobs.spawn(function() return self.port:containers(count) end, {owner = self}).promise:await()
        if not containers then
            error(problem, 0)
        end
        if generation == self.listGeneration then
            self.vessels, self.containers = vessels, containers
            self.vesselList:setItems(vessels)
            self.containerList:setItems(containers)
            self.filledGeneration = generation
            local action = self.afterFill
            self.afterFill = nil
            if action then
                action()
            end
        end
    end, {owner = self})
end

-- Runs `action` once the lists hold the items of the last fill, at once when they already do, since the jobs of a fill may still run.
function BusyInterface:whenFilled(action)
    if self.filledGeneration == self.listGeneration then
        action()
        return
    end
    self.afterFill = action
end

function BusyInterface:setRate(rate)
    self.rate = rate
    self.readout:set('changeRate', 'selected', rate)
end

function BusyInterface:setCharts(shown)
    self.showCharts = shown
    self.readout:set('charts', 'checked', shown)
end

function BusyInterface:nextRate()
    for index, rate in ipairs(BusyInterface.rates) do
        if rate.id == self.rate then
            self:setRate(BusyInterface.rates[index % #BusyInterface.rates + 1].id)
            return
        end
    end
end

function BusyInterface:nextCards(direction)
    for index, option in ipairs(BusyInterface.cardCounts) do
        if tonumber(option.id) == #self.metrics then
            local following = BusyInterface.cardCounts[index + direction]
            if following then
                self:showCards(tonumber(following.id))
            end
            return
        end
    end
end

-- Shows the value, the bar and the badge of every card, each through "gui:set" only when it changed.
function BusyInterface:showMetrics()
    local alerts = 0
    for _, metric in ipairs(self.metrics) do
        local kind = metric.kind
        local share = (metric.value - kind.low) / (kind.high - kind.low)
        local tone = share > 0.85 and 'danger' or share > 0.6 and 'warning' or 'success'
        if tone == 'danger' then
            alerts = alerts + 1
        end
        self:change(metric.id .. '-value', 'text', string.format('%.0f', metric.value))
        self:change(metric.id .. '-bar', 'value', math.floor(share * 100 + 0.5) / 100)
        if self:change(metric.id .. '-badge', 'tone', tone) then
            self:change(metric.id .. '-badge', 'text', tone == 'danger' and 'Alert' or tone == 'warning' and 'Busy' or 'Normal')
            self:change(metric.id .. '-bar', 'tone', tone == 'success' and 'accent' or tone)
        end
    end
    self:change('alerts', 'text', alerts == 0 and 'No alerts' or alerts == 1 and 'One alert' or alerts .. ' alerts')
    self:change('alerts', 'tone', alerts == 0 and 'success' or 'danger')
end

-- Moves the vessels and the containers in view and binds them again, which costs only the rows that show.
function BusyInterface:advanceLists(dt)
    if not self.vessels then
        return
    end
    local changed = {}
    local first, last = self.vesselList:visibleRange()
    if first then
        self.port:stepVessels(self.vessels, first, last, dt, changed)
        if #changed > 0 then
            self.vesselList:reload(changed)
        end
    end
    first, last = self.containerList:visibleRange()
    if first then
        changed = {}
        self.port:stepContainers(self.containers, first, last, BusyInterface.containerChanges, changed)
        if #changed > 0 then
            self.containerList:reload(changed)
        end
    end
end

function BusyInterface:craneMoves()
    local total, cranes = 0, {}
    for _, metric in ipairs(self.metrics) do
        if metric.kind == Port.metricKinds[1] then
            total = total + metric.value
            cranes[#cranes + 1] = metric.value
        end
    end
    return total, cranes
end

-- Advances the simulation by `dt` and shows it: the cards, the lists in view and the history of the line chart.
function BusyInterface:tick(dt)
    self.port:stepMetrics(self.metrics, dt)
    self:showMetrics()
    self:advanceLists(dt)
    self.history:push((self:craneMoves()))
end

function BusyInterface:liveValues(dt)
    self.sinceTick = self.sinceTick + dt
    if self.rate == 'frame' or self.sinceTick >= BusyInterface.tenth then
        self:tick(self.sinceTick)
        self.sinceTick = 0
    end
    self.sinceTable = self.sinceTable + dt
    if self.sinceTable >= BusyInterface.tableInterval then
        self.gui:set('berths', {rows = self.port:stepBerths(self.sinceTable)})
        self.changes = self.changes + 1
        self:change('clock', 'text', Port.clockText(self.port.clock))
        self.sinceTable = 0
    end
    self.sinceEvent = self.sinceEvent + dt
    if self.sinceEvent >= BusyInterface.feedInterval then
        self.sinceEvent = 0
        self.feed:insert(#self.events + 1, {self.port:nextEvent()})
        if #self.events > BusyInterface.feedSize then
            self.feed:remove(1, #self.events - BusyInterface.feedSize)
        end
    end
end

function BusyInterface:update(dt)
    BusyInterface.super.update(self, dt)
    if input.pressed('moreCards') then
        self:nextCards(1)
    end
    if input.pressed('fewerCards') then
        self:nextCards(-1)
    end
    if input.pressed('rate') then
        self:nextRate()
    end
    if self.rate ~= 'paused' then
        debugging.beginScope('liveValues')
        self:liveValues(dt)
        debugging.endScope()
    end

    if self.readout:update(dt) then
        local readout = self.readout
        local stats = readout.stats
        local cells = stats.objects.UiCell
        local changes = self.changes / readout.span
        self.changes = 0
        readout:show('changes', Readout.count(changes))
        readout:show('uiTime', Readout.milliseconds(Readout.scope('ui')))
        readout:show('liveTime', Readout.milliseconds(Readout.scope('liveValues')))
        readout:show('items', Readout.count(self.vessels and #self.vessels + #self.containers + #self.events or 0))
        readout:show('cells', Readout.count(cells and cells.alive or 0))
        readout:show('memory', string.format('%.1f MB', stats.memory.scripts / 1048576))
        self:status(string.format('%d cards with values changing %s, %s items in each list, %s changes per second, at %.0f frames per second.', #self.metrics, BusyInterface.rateNames[self.rate], Readout.count(self.itemCount), Readout.count(changes), stats.frame.fps))
    end
end

-- The logo and the charts draw over the screen in the spaces the dashboard leaves open for them, with the linear filter of painted art.
function BusyInterface:ui()
    graphics2d.beginScreen()
    local logo = self.gui:bounds('logo')
    if logo then
        graphics2d.draw(self.logo, logo.x, logo.y, {width = logo.width, height = logo.height, pivotX = 0, pivotY = 0, layer = 2})
    end
    if not self.showCharts then
        return
    end
    for id, icon in pairs(self.icons) do
        local rect = self.gui:bounds(id)
        if rect then
            Charts.panel(rect)
            graphics2d.drawVector(icon, rect.x + 16, rect.y + 14, {width = BusyInterface.iconSize, height = BusyInterface.iconSize, pivotX = 0, pivotY = 0, color = Charts.line, layer = 2})
        end
    end
    local throughput = self.gui:bounds('throughput')
    if throughput then
        local _, cranes = self:craneMoves()
        Charts.lineChart(throughput, self.history:values(), #cranes * 24)
    end
    local berths = self.gui:bounds('berthChart')
    if berths then
        local values, tones, names = {}, {}, {}
        for index, berth in ipairs(self.port.berths) do
            values[index], tones[index], names[index] = berth.progress, Port.stages[berth.stage].tone, tostring(index)
        end
        Charts.barChart(berths, values, tones, names)
    end
    local share = self.gui:bounds('cranes')
    if share then
        local total, cranes = self:craneMoves()
        Charts.ringChart(share, cranes, string.format('%.0f', total), 'Per hour')
    end
end

return BusyInterface
