local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Overview = require('overview')
local Page = require('page')
local Parts = require('parts')
local Style = require('style')
local Text = require('text')

-- The frame around the pages: a rail at the side of a wide screen or a bar at the bottom of a narrow one, and the title of the page with the clock.
local Panel = {}
Panel.__index = Panel

-- The width in UI units from which the tabs stand in a rail at the side.
Panel.wideWidth = 1180
Panel.railWidth = 108
Panel.barHeight = 84

local tabs = {
    {id = 'overview', label = 'Home', icon = 'home'},
    {id = 'rooms', label = 'Rooms', icon = 'bulb'},
    {id = 'climate', label = 'Climate', icon = 'thermostat'},
    {id = 'security', label = 'Security', icon = 'shield'},
    {id = 'energy', label = 'Energy', icon = 'energy'},
    {id = 'scenes', label = 'Scenes', icon = 'moon'},
    {id = 'devices', label = 'Devices', icon = 'devices'},
}
local titles = {}
for _, tab in ipairs(tabs) do
    titles[tab.id] = tab.label
end

function Panel.new(owner, home)
    local self = setmetatable({}, Panel)
    self.gui = ui.mount(ui.stack{anchor = 'stretch',
        ui.stack{id = 'content', anchor = 'stretch', anchorTo = 'parent'},
        ui.row{id = 'header', anchor = 'stretchTop', anchorTo = 'parent', gap = Style.space.l,
            ui.label{id = 'section', text = 'Home', font = 'title', grow = 1, wrap = false, minScale = 0.8},
            ui.label{id = 'clock', text = '', font = 'heading', color = 'textMuted', wrap = false},
        },
        ui.stack{id = 'navigation', anchor = 'stretchLeft', anchorTo = 'parent'},
    }, {owner = owner, sharedFocus = true})

    local pages = {{id = 'overview', root = function() return Overview(home, function(id) self.tabs:select(id) end) end}}
    for index = 2, #tabs do
        local id = tabs[index].id
        pages[index] = {id = id, root = function() return Page(id, home) end}
    end
    self.tabs = ui.newNavigationTabs{gui = self.gui, id = 'content', tabs = pages, owner = owner}
    self.tabs:on('change', function(event)
        self.gui:set('section', {text = titles[event.selected]})
        self:position()
        self:updateSelection()
    end, {owner = owner})
    ui.setMessageArea{gui = self.gui, id = 'content'}
    self:layout()
    self:update(home.minute)
    return self
end

-- A bar at the bottom has no room for the scenes, which the first page shows.
function Panel:hasTab(id)
    return self.wide or id ~= 'scenes'
end

function Panel:updateSelection()
    for _, tab in ipairs(tabs) do
        if self:hasTab(tab.id) then
            local selected = tab.id == self.tabs.selected
            self.gui:set('tab-' .. tab.id, {checked = selected, iconColor = selected and 'accentText' or 'textMuted'})
        end
    end
end

function Panel:navigation()
    local buttons = {}
    local style = {
        metrics = {iconSize = self.wide and 30 or 28, controlPaddingX = 2, contentSpacing = 4}, fonts = {button = {size = self.wide and 17 or 16, bold = false}},
        color = 'textMuted', radius = Style.radius.tile, checked = {color = 'text'},
    }
    for _, tab in ipairs(tabs) do
        if self:hasTab(tab.id) then
            buttons[#buttons + 1] = ui.button{id = 'tab-' .. tab.id, text = tab.label, accessibilityLabel = tab.label, icon = Parts.image(tab.icon), iconPlacement = 'top', iconColor = 'textMuted',
                variant = 'toolbar', height = self.wide and 80 or 68, grow = self.wide and 0 or 1, style = style, align = 'stretch', onClick = function() self.tabs:select(tab.id) end}
        end
    end
    if self.wide then
        return {ui.column{anchor = 'stretch', anchorTo = 'parent', gap = Style.space.s, alignItems = 'stretch',
            ui.row{justify = 'center', height = 72, ui.image{image = 'icons/haylen.svg', width = 40, height = 48, accessibilityLabel = 'Haylen'}},
            ui.column{gap = Style.space.xs, children = buttons},
        }}
    end
    return {ui.panel{anchor = 'stretch', anchorTo = 'parent', padding = Style.space.s, gap = 0, ui.row{gap = 2, alignItems = 'stretch', children = buttons}}}
end

function Panel:position()
    local wide, overview = self.wide, self.tabs.selected == 'overview'
    local edge = Style.space.l
    local top = wide and Style.space.l or Style.space.s
    local start = wide and Panel.railWidth + edge * 2 or edge
    local header = overview and 0 or 72
    self.gui:set('header', {visible = not overview, height = header, margin = {top, edge + Style.space.s, 0, start + Style.space.s}})
    self.gui:set('content', {margin = {top + header, edge, wide and 0 or Panel.barHeight + Style.space.l, start}})
end

function Panel:layout()
    local safe = viewport.safeRect()
    local units = ui.scaling().units
    local wide = safe.width / units >= Panel.wideWidth
    if self.wide == wide then
        return
    end
    self.wide = wide
    local edge = Style.space.l
    self.gui:set('navigation', {
        anchor = wide and 'stretchLeft' or 'stretchBottom', width = Panel.railWidth, height = Panel.barHeight,
        margin = wide and {edge, 0, edge, edge} or {0, Style.space.s, Style.space.s, Style.space.s},
    })
    self:position()
    self.gui:replaceChildren('navigation', self:navigation())
    self:updateSelection()
end

function Panel:update(minute)
    local clock = math.floor(minute)
    if self.clock ~= clock then
        self.clock = clock
        self.gui:set('clock', {text = Text.clock(clock * 60)})
    end
end

function Panel:close()
    self.tabs:close()
    self.gui:close()
end

return Panel
