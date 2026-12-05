local assets = require('haylen.assets')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Page = require('page')
local Style = require('style')
local Text = require('text')

local Panel = {}
Panel.__index = Panel

local tabs = {
    {id = 'overview', title = 'Overview', label = 'Home', icon = 'overview'},
    {id = 'rooms', title = 'Rooms', label = 'Rooms', icon = 'rooms'},
    {id = 'climate', title = 'Climate', label = 'Climate', icon = 'thermostat'},
    {id = 'security', title = 'Security', label = 'Security', icon = 'shield'},
    {id = 'energy', title = 'Energy', label = 'Energy', icon = 'energy'},
    {id = 'devices', title = 'Devices', label = 'Devices', icon = 'devices'},
}
local titles = {}
for _, tab in ipairs(tabs) do
    titles[tab.id] = tab.title
end

local symbols = {
    'battery', 'bed', 'bell', 'blinds', 'bulb', 'clock', 'desk', 'devices', 'door', 'drop', 'energy', 'film', 'haylen',
    'kitchen', 'lock', 'minus', 'moon', 'overview', 'parcel', 'pause', 'play', 'plus', 'rooms', 'shield', 'sofa', 'speaker',
    'sun', 'thermostat', 'unlock', 'washer',
}

function Panel.loadIcons()
    local pending, textures = {}, {}
    for index, name in ipairs(symbols) do
        local image = assets.vectorImage('icons/' .. name .. '.svg')
        pending[index] = image:rasterize(name == 'haylen' and 0.38 or 3)
    end
    for index, name in ipairs(symbols) do
        local texture, message = pending[index]:await()
        textures[name] = assert(texture, message)
    end
    return textures
end

function Panel.new(owner, home, icons, artwork)
    local self = setmetatable({}, Panel)
    for key, texture in pairs(icons) do
        ui.setImage('@home-' .. key, texture)
    end
    ui.setImage('@home-shade', Style.load())
    ui.setImage('@home-artwork', artwork)

    self.gui = ui.mount(ui.stack{anchor = 'stretch',
        ui.stack{id = 'content', anchor = 'stretch', anchorTo = 'parent'},
        ui.row{id = 'header', anchor = 'stretchTop', anchorTo = 'parent', gap = 13,
            ui.label{id = 'section', text = 'Overview', font = 'title', grow = 1, wrap = false, minScale = 0.8},
            ui.icon{image = '@home-clock', size = 23, color = 'accentText'},
            ui.label{id = 'clock', text = '', font = 'heading', wrap = false},
        },
        ui.stack{id = 'navigation', anchor = 'stretchLeft', anchorTo = 'parent'},
    }, {owner = owner, sharedFocus = true})

    local pages = {}
    for index, tab in ipairs(tabs) do
        pages[index] = {id = tab.id, root = function() return Page(tab.id, home) end}
    end
    self.tabs = ui.navigationTabs{gui = self.gui, id = 'content', tabs = pages, owner = owner, onChange = function(event)
        self.gui:set('section', {text = titles[event.selected]})
        self:updateSelection()
    end}
    self:layout()
    self:update(home.minute)
    return self
end

function Panel:updateSelection()
    local selected = self.tabs.selected
    for _, tab in ipairs(tabs) do
        self.gui:set('tab-' .. tab.id, {checked = tab.id == selected, iconColor = tab.id == selected and 'accentText' or 'textMuted'})
    end
end

function Panel:navigation(wide)
    local buttons = {}
    local colors = {accentText = Style.color.sky}
    local rail = {colors = colors, metrics = {iconSize = 26, controlPaddingX = 11, contentSpacing = 10}, fonts = {button = {size = 20}}}
    local compact = {colors = colors, metrics = {iconSize = 24, controlPaddingX = 0, contentSpacing = 3, controlRadius = 12}, fonts = {button = {size = 15.5}}}
    for index, tab in ipairs(tabs) do
        buttons[index] = ui.button{
            id = 'tab-' .. tab.id, text = tab.label, accessibilityLabel = tab.label,
            icon = '@home-' .. tab.icon, iconPlacement = wide and 'start' or 'top', iconColor = 'textMuted',
            variant = 'toolbar', justify = wide and 'start' or 'center', height = wide and 59 or 67,
            grow = wide and 0 or 1, style = wide and rail or compact, align = 'stretch',
            onClick = function() self.tabs:select(tab.id) end,
        }
    end
    local body
    if wide then
        body = ui.panel{
            anchor = 'stretch', anchorTo = 'parent', style = Style.rail, padding = {25, 11}, gap = 12,
            ui.row{
                gap = 7, padding = {6, 4, 23, 4},
                ui.icon{image = '@home-haylen', size = 31},
                ui.column{gap = 0, ui.label{text = 'Haylen', font = 'heading'}, ui.label{text = 'Smart Home', font = 'caption', color = 'textMuted', wrap = false}},
            },
            ui.column{gap = 5, children = buttons},
            ui.spacer{grow = 1},
            ui.statusIndicator{text = 'Simulation', tone = 'information', margin = {0, 0, 0, 5}},
        }
    else
        body = ui.panel{anchor = 'stretch', anchorTo = 'parent', style = Style.rail, padding = {5, 7}, gap = 0,
            ui.row{gap = 2, alignItems = 'stretch', children = buttons},
        }
    end
    return {body}
end

function Panel:layout()
    local safe = viewport.safeRect()
    local _, units = ui.scale()
    local wide = safe.width / units >= 1180
    if self.wide == wide then
        return
    end
    self.wide = wide
    local rail, edge, header = 166, wide and 25 or 18, wide and 91 or 77
    local left = wide and rail + edge or edge
    self.gui:set('header', {height = header, margin = {0, edge, 0, left}})
    self.gui:set('content', {margin = {header + 4, edge, wide and 10 or 80, left}})
    self.gui:set('navigation', {anchor = wide and 'stretchLeft' or 'stretchBottom', width = rail, height = 76})
    self.gui:replaceChildren('navigation', self:navigation(wide))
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
    self.gui:unmount()
    for _, key in ipairs(symbols) do
        ui.removeImage('@home-' .. key)
    end
    ui.removeImage('@home-shade')
    ui.removeImage('@home-artwork')
end

return Panel
