local assets = require('haylen.assets')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Drive = require('drive')
local Media = require('media')
local Text = require('text')

local Console = haylen.class('DashboardConsole', ui.Screen)

local titles = {navigation = 'Navigation', music = 'Music', phone = 'Phone', apps = 'Apps', settings = 'Settings'}
local surface = {colors = {panel = '#FF0B2239', border = '#FF205273'}, metrics = {panelRadius = 17, borderWidth = 1}}
local pickedStyle = {metrics = {iconSize = 25}, colors = {raised = '#FF122B47', border = '#FF2F678A', accent = '#FF174E72', accentHover = '#FF216A94', accentStrong = '#FF1B5B83'}}
local glyph = {metrics = {iconSize = 24, controlPaddingX = 8}}

local symbols = {
    'apps', 'close', 'cruise', 'flag', 'lane', 'leaf', 'minus', 'music', 'navigation', 'next',
    'pause', 'phone', 'play', 'plus', 'previous', 'reset', 'settings', 'traction', 'trip', 'volume',
}

function Console.loadIcons()
    local pending, textures = {}, {}
    for index, name in ipairs(symbols) do
        local vector = assets.vectorImage('icons/' .. name .. '.svg')
        pending[index] = vector:rasterizeAsync(3)
    end
    for index, name in ipairs(symbols) do
        local image, message = pending[index]:await()
        textures[name] = assert(image, message)
    end
    return textures
end

function Console.installIcons(textures)
    for name, image in pairs(textures) do
        ui.setImage('@cockpit-' .. name, image)
    end
end

function Console.removeIcons()
    for _, name in ipairs(symbols) do
        ui.removeImage('@cockpit-' .. name)
    end
end

function Console.icon(name, size)
    return ui.icon{image = '@cockpit-' .. name, size = size, color = 'accentText'}
end

function Console.action(options)
    options.style = pickedStyle
    options.align = options.align or 'stretch'
    options.iconColor = 'text'
    options.cursor = 'pointingHand'
    return ui.button(options)
end

function Console:init(page, drive, media, home)
    self.page, self.drive, self.media, self.home = page, drive, media, home
    self.labels = {}
end

function Console:build()
    if self.page == 'home' then
        return ui.stack{}
    end
    return ui.column{
        padding = {18, 23, 18, 23}, gap = 12,
        ui.row{
            height = 55, gap = 14,
            Console.icon(self.page, 34),
            ui.label{id = 'console-title', text = titles[self.page], font = 'title', grow = 1, wrap = false, minScale = 0.82},
            ui.button{icon = '@cockpit-close', accessibilityLabel = 'Close', width = 45, height = 44, style = glyph, variant = 'toolbar', onClick = self.home},
        },
        ui.divider{},
        ui.scroll{grow = 1, align = 'stretch', self[self.page](self)},
    }
end

function Console:navigation()
    local drive = self.drive
    local rows = {}
    for index, route in ipairs(Drive.routes) do
        rows[index] = Console.action{
            id = 'route-' .. index, text = route.name, icon = '@cockpit-flag', justify = 'start', height = 59,
            onClick = function()
                drive:startRoute(index)
                self.home()
            end,
        }
    end
    return ui.column{
        gap = 11,
        ui.row{
            gap = 10,
            Console.icon('navigation', 22),
            ui.label{id = 'active-route', text = '', font = 'caption', grow = 1},
        },
        table.unpack(rows),
    }
end

function Console:music()
    local media = self.media
    return ui.column{
        gap = 16,
        ui.panel{
            style = surface, padding = 15,
            ui.row{
                gap = 14,
                Console.icon('music', 44),
                ui.column{
                    grow = 1, gap = 5,
                    ui.label{id = 'track', text = Media.tracks[media.index].name, font = 'heading'},
                    ui.label{id = 'transport-status', text = '', font = 'caption'},
                },
            },
        },
        ui.row{
            gap = 8,
            Console.action{icon = '@cockpit-previous', accessibilityLabel = 'Previous', width = 56, height = 55, onClick = function() media:changeTrack(-1) end},
            Console.action{id = 'play', text = 'Play', icon = '@cockpit-play', variant = 'primary', grow = 1, height = 55, onClick = function() media:toggleMusic() end},
            Console.action{icon = '@cockpit-next', accessibilityLabel = 'Next', width = 56, height = 55, onClick = function() media:changeTrack(1) end},
        },
        ui.row{gap = 9, Console.icon('volume', 22), ui.label{text = 'Volume', grow = 1, font = 'caption'}, ui.label{id = 'volume-value', text = '', font = 'caption'}},
        ui.slider{id = 'volume', min = 0, max = 1, value = media.volume, step = 0.05, align = 'stretch', accessibilityLabel = 'Volume', onChange = function(event) media:setVolume(event.value) end},
    }
end

function Console:phone()
    local media = self.media
    local contacts = {}
    for index, contact in ipairs(Media.contacts) do
        contacts[index] = Console.action{id = 'call-' .. index, text = 'Call ' .. contact, icon = '@cockpit-phone', justify = 'start', height = 50, onClick = function() media:dial(contact) end}
    end
    return ui.column{
        gap = 9,
        ui.panel{
            style = surface, padding = {11, 14},
            ui.row{
                gap = 13,
                Console.icon('phone', 33),
                ui.column{
                    grow = 1, gap = 4,
                    ui.label{id = 'call-status', text = 'Select a contact', font = 'heading'},
                    ui.label{text = 'Simulated call', font = 'caption'},
                },
            },
        },
        ui.column{gap = 8, table.unpack(contacts)},
        Console.action{id = 'hang-up', text = 'Hang up', variant = 'destructive', enabled = false, onClick = function() media:hangUp() end},
    }
end

function Console:apps()
    local drive = self.drive
    return ui.column{
        gap = 11,
        ui.panel{style = surface, padding = 15, gap = 7,
            ui.row{gap = 10, Console.icon('trip', 29), ui.label{id = 'trip-status', text = '', font = 'heading'}},
            ui.label{id = 'trip-details', text = '', font = 'caption'},
        },
        Console.action{text = 'Reset Trip A', icon = '@cockpit-reset', justify = 'start', height = 52, onClick = function() drive:resetTrip() end},
        Console.action{text = 'Restart route', icon = '@cockpit-navigation', justify = 'start', height = 52, onClick = function()
            drive:startRoute(drive.routeIndex)
            self.home()
        end},
    }
end

function Console.setting(label, symbol, drive, field)
    return ui.row{
        gap = 11, height = 43,
        Console.icon(symbol, 24),
        ui.label{text = label, grow = 1, font = 'body', accessibilityHidden = true},
        ui.toggle{accessibilityLabel = label, checked = drive[field], onChange = function(event) drive[field] = event.checked end},
    }
end

function Console:settings()
    local drive = self.drive
    return ui.column{
        gap = 7,
        ui.panel{style = surface, padding = {4, 13}, gap = 0,
            Console.setting('Eco mode', 'leaf', drive, 'eco'),
            ui.divider{},
            Console.setting('Lane assist', 'lane', drive, 'laneAssist'),
            ui.divider{},
            Console.setting('Wet road', 'traction', drive, 'wet'),
            ui.divider{},
            Console.setting('Pause driving', 'pause', drive, 'paused'),
        },
        ui.row{
            gap = 9, alignItems = 'center',
            Console.icon('cruise', 25),
            ui.label{id = 'cruise-speed', text = '', font = 'caption', grow = 1},
            Console.action{icon = '@cockpit-minus', width = 48, accessibilityLabel = 'Decrease cruise speed', onClick = function() drive:changeCruise(-5) end},
            Console.action{icon = '@cockpit-plus', width = 48, accessibilityLabel = 'Increase cruise speed', onClick = function() drive:changeCruise(5) end},
        },
    }
end

function Console:setText(id, text)
    if self.labels[id] ~= text then
        self.labels[id] = text
        self.gui:set(id, {text = text})
    end
end

function Console:update()
    local page, media, drive = self.page, self.media, self.drive
    if page == 'navigation' then
        if self.route ~= drive.routeIndex then
            self.route = drive.routeIndex
            self:setText('active-route', 'Current destination · ' .. drive.route.name)
            for index in ipairs(Drive.routes) do
                self.gui:set('route-' .. index, {variant = index == self.route and 'primary' or 'default'})
            end
        end
    elseif page == 'music' then
        self:setText('track', Media.tracks[media.index].name)
        self:setText('volume-value', Text.format('%d %%', media.volume * 100, 1))
        local playing = media:playing()
        if self.playing ~= playing then
            self.playing = playing
            self.gui:set('play', {text = playing and 'Pause' or 'Play', icon = playing and '@cockpit-pause' or '@cockpit-play'})
            self:setText('transport-status', playing and 'Playing' or 'Paused')
        end
    elseif page == 'phone' then
        self:updatePhone()
    elseif page == 'apps' then
        self:setText('trip-status', Text.format('Trip A · %.1f km', drive.trip.distance, 0.1))
        self:setText('trip-details', Text.duration(drive.trip.seconds) .. ' driving')
    elseif page == 'settings' then
        self:setText('cruise-speed', Text.format('Cruise · %d km/h', drive.cruise, 1))
    end
end

function Console:updatePhone()
    local media = self.media
    local state = media.callState
    if self.callState ~= state then
        self.callState = state
        for index in ipairs(Media.contacts) do
            self.gui:set('call-' .. index, {enabled = state == 'idle'})
        end
        self.gui:set('hang-up', {enabled = state ~= 'idle'})
    end
    if state == 'dialing' then
        self:setText('call-status', 'Calling · ' .. media.contact)
    elseif state == 'connected' then
        local seconds = math.floor(media.callTime)
        local time = string.format('%02d:%02d', seconds // 60, seconds % 60)
        self:setText('call-status', media.contact .. ' · ' .. time)
    else
        self:setText('call-status', 'Select a contact')
    end
end

return Console
