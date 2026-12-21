local assets = require('haylen.assets')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Overview = require('overview')
local Page = require('page')
local Style = require('style')
local Text = require('text')

local Panel = {}
Panel.__index = Panel

local tabs = {
    {id = 'overview', label = 'Home', icon = 'overview'},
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

local symbols = {
    'battery', 'bed', 'bell', 'blinds', 'bulb', 'chevron', 'clock', 'cloud', 'desk', 'devices', 'door', 'drop', 'energy',
    'film', 'haylen', 'heat', 'kitchen', 'lock', 'minus', 'moon', 'overview', 'parcel', 'partly', 'pause', 'play', 'plus',
    'rain', 'shield', 'snow', 'sofa', 'speaker', 'sun', 'thermostat', 'track', 'unlock', 'washer',
}

function Panel.loadIcons()
    local pending, textures = {}, {}
    for index, name in ipairs(symbols) do
        local image = assets.vectorImage('icons/' .. name .. '.svg')
        pending[index] = image:rasterizeAsync(name == 'haylen' and 0.38 or 4)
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
    for key, texture in pairs(Style.load()) do
        ui.setImage('@home-' .. key, texture)
    end
    ui.setImage('@home-artwork', artwork)
    self.gui = ui.mount(ui.stack{anchor = 'stretch',
        ui.image{image = '@home-backdrop', fit = 'fill', anchor = 'stretch', anchorTo = 'parent', accessibilityHidden = true},
        ui.panel{id = 'surface', style = Style.group, anchor = 'stretch', anchorTo = 'parent', padding = 3},
        ui.stack{id = 'content', anchor = 'stretch', anchorTo = 'parent'},
        ui.row{id = 'header', anchor = 'stretchTop', anchorTo = 'parent', gap = 15,
            ui.label{id = 'section', text = 'Home', font = 'title', grow = 1, wrap = false, minScale = 0.8},
            ui.icon{image = '@home-clock', size = 23, color = 'accentText'},
            ui.label{id = 'clock', text = '', font = 'heading', wrap = false},
        },
        ui.stack{id = 'navigation', anchor = 'stretchLeft', anchorTo = 'parent'},
    }, {owner = owner, sharedFocus = true})

    local pages = {{id = 'overview', root = function() return Overview(home, function(id) self.tabs:select(id) end) end}}
    for index = 2, #tabs do
        local id = tabs[index].id
        pages[index] = {id = id, root = function() return Page(id, home) end}
    end
    self.tabs = ui.newNavigationTabs{gui = self.gui, id = 'content', tabs = pages, owner = owner, onChange = function(event)
        self.gui:set('section', {text = titles[event.selected]})
        self:position()
        self:updateSelection()
    end}
    self:layout()
    self:update(home.minute)
    return self
end

function Panel:updateSelection()
    for _, tab in ipairs(tabs) do
        if self.wide or tab.id ~= 'scenes' then
            local selected = tab.id == self.tabs.selected
            self.gui:set('tab-' .. tab.id, {checked = selected, iconColor = selected and 'accentText' or 'textMuted'})
            if self.wide then
                self.gui:set('indicator-' .. tab.id, {visible = selected})
            end
        end
    end
end

function Panel:navigation(wide)
    local buttons = {}
    local colors = {accentText = Style.color.sky, selection = '#FF2A3E57'}
    local rail = {colors = colors, metrics = {iconSize = 33, controlPaddingX = 1, controlRadius = 20}}
    local compact = {colors = colors, metrics = {iconSize = 24, controlPaddingX = 0, contentSpacing = 3, controlRadius = 12}, fonts = {button = {size = 15}}}
    for _, tab in ipairs(tabs) do
        if wide or tab.id ~= 'scenes' then
            local button = ui.button{
                id = 'tab-' .. tab.id, text = not wide and tab.label or nil, accessibilityLabel = tab.label, tooltip = wide and tab.label or nil,
                icon = '@home-' .. tab.icon, iconPlacement = wide and 'start' or 'top', iconColor = 'textMuted',
                variant = 'toolbar', height = wide and 74 or 63, grow = wide and 0 or 1, style = wide and rail or compact, align = 'stretch',
                onClick = function() self.tabs:select(tab.id) end,
            }
            if wide then
                buttons[#buttons + 1] = ui.stack{height = 74,
                    button,
                    ui.panel{id = 'indicator-' .. tab.id, anchor = 'left', anchorTo = 'parent', width = 6, height = 43, padding = 1,
                        style = {colors = {panel = Style.color.sky}, metrics = {panelRadius = 3}}},
                }
            else
                buttons[#buttons + 1] = button
            end
        end
    end
    if wide then
        return {ui.panel{anchor = 'stretch', anchorTo = 'parent', style = Style.rail, padding = {23, 9}, gap = 18,
            ui.column{gap = 7, alignItems = 'center',
                ui.panel{width = 68, height = 68, padding = 11, style = {colors = {panel = '#FF32394C'}, metrics = {panelRadius = 34}},
                    ui.row{justify = 'center', grow = 1, ui.icon{image = '@home-haylen', size = 44}},
                },
                ui.label{text = 'Haylen', font = 'caption', color = 'textMuted'},
            },
            ui.column{gap = 7, margin = {26, 0, 0, 0}, children = buttons},
            ui.spacer{grow = 1},
            ui.label{text = 'Demo', font = 'caption', color = 'textMuted', textAlign = 'center'},
        }}
    end
    return {ui.panel{anchor = 'stretch', anchorTo = 'parent', style = Style.rail, padding = {6, 8}, gap = 0,
        ui.row{gap = 2, alignItems = 'stretch', children = buttons},
    }}
end

function Panel:position()
    local wide, overview = self.wide, self.tabs.selected == 'overview'
    local left, edge = wide and 143 or 17, wide and 28 or 17
    local top, bottom = wide and 28 or 12, wide and 28 or 81
    local header = overview and 0 or 78
    self.gui:set('header', {visible = not overview, height = header, margin = {top, edge, 0, left}})
    self.gui:set('surface', {visible = wide, margin = {top - 9, edge - 10, bottom - 10, left - 10}})
    self.gui:set('content', {margin = {top + header, edge, bottom, left}})
end

function Panel:layout()
    local safe = viewport.safeRect()
    local _, units = ui.scale()
    local wide = safe.width / units >= 1180
    if self.wide == wide then
        return
    end
    self.wide = wide
    self.gui:set('navigation', {
        anchor = wide and 'stretchLeft' or 'stretchBottom', width = 106, height = 76,
        margin = wide and {17, 0, 17, 15} or {0, 7, 3, 7},
    })
    self:position()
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
    self.gui:close()
    for _, key in ipairs(symbols) do
        ui.removeImage('@home-' .. key)
    end
    ui.removeImage('@home-shade')
    ui.removeImage('@home-artwork')
    ui.removeImage('@home-backdrop')
end

return Panel
