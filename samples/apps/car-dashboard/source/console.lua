local haylen = require('haylen')
local ui = require('haylen.ui')

local Drive = require('drive')
local Media = require('media')
local Text = require('text')

local Console = haylen.class('DashboardConsole', ui.Screen)

local titles = {navigation = 'Navegação', music = 'Música', phone = 'Telefone', apps = 'Apps', settings = 'Configurações'}
local surface = {colors = {panel = '#FF0B2239', border = '#FF205273'}, metrics = {panelRadius = 17, borderWidth = 1}}
local pickedStyle = {colors = {raised = '#FF122B47', border = '#FF2F678A', accent = '#FF174E72', accentHover = '#FF216A94', accentStrong = '#FF1B5B83'}}
local glyph = {metrics = {iconSize = 24, controlPaddingX = 8}}

local function icon(name, size)
    return ui.icon{image = 'icons/' .. name .. '.svg', size = size, color = 'accentText'}
end

local function action(options)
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
            align = 'center', height = 55, gap = 12,
            ui.panel{width = 48, height = 46, padding = 0, alignItems = 'center', justify = 'center', style = surface, icon(self.page, 26)},
            ui.label{id = 'console-title', text = titles[self.page], font = 'title', grow = 1, wrap = false, minScale = 0.82},
            ui.button{icon = 'icons/close.svg', accessibilityLabel = 'Fechar', width = 45, height = 44, style = glyph, variant = 'toolbar', onClick = self.home},
        },
        ui.divider{},
        ui.scroll{grow = 1, align = 'stretch', self[self.page](self)},
    }
end

function Console:navigation()
    local drive = self.drive
    local rows = {}
    for index, route in ipairs(Drive.routes) do
        rows[index] = action{
            id = 'route-' .. index, text = route.name, icon = 'icons/flag.svg', justify = 'start', height = 59,
            onClick = function()
                drive:startRoute(index)
                self.home()
            end,
        }
    end
    return ui.column{
        gap = 11,
        ui.row{
            align = 'center', gap = 10,
            icon('navigation', 22),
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
                align = 'center', gap = 14,
                icon('music', 44),
                ui.column{
                    grow = 1, gap = 5,
                    ui.label{id = 'track', text = Media.tracks[media.index].name, font = 'heading'},
                    ui.label{id = 'transport-status', text = '', font = 'caption'},
                },
            },
        },
        ui.row{
            align = 'center', gap = 8,
            action{icon = 'icons/previous.svg', accessibilityLabel = 'Anterior', width = 56, height = 55, onClick = function() media:changeTrack(-1) end},
            action{id = 'play', text = 'Reproduzir', icon = 'icons/play.svg', variant = 'primary', grow = 1, height = 55, onClick = function() media:toggleMusic() end},
            action{icon = 'icons/next.svg', accessibilityLabel = 'Próxima', width = 56, height = 55, onClick = function() media:changeTrack(1) end},
        },
        ui.row{align = 'center', gap = 9, icon('volume', 22), ui.label{text = 'Volume', grow = 1, font = 'caption'}, ui.label{id = 'volume-value', text = '', font = 'caption'}},
        ui.slider{id = 'volume', min = 0, max = 1, value = media.volume, step = 0.05, align = 'stretch', accessibilityLabel = 'Volume', onChange = function(event) media:setVolume(event.value) end},
    }
end

function Console:phone()
    local media = self.media
    local contacts = {}
    for index, contact in ipairs(Media.contacts) do
        contacts[index] = action{id = 'call-' .. index, text = 'Ligar para ' .. contact, icon = 'icons/phone.svg', justify = 'start', height = 50, onClick = function() media:dial(contact) end}
    end
    return ui.column{
        gap = 9,
        ui.panel{
            style = surface, padding = {11, 14},
            ui.row{
                align = 'center', gap = 13,
                icon('phone', 33),
                ui.column{
                    grow = 1, gap = 4,
                    ui.label{id = 'call-status', text = 'Selecione um contato', font = 'heading'},
                    ui.label{text = 'Chamada simulada', font = 'caption'},
                },
            },
        },
        ui.column{gap = 8, table.unpack(contacts)},
        action{id = 'hang-up', text = 'Encerrar chamada', variant = 'destructive', enabled = false, onClick = function() media:hangUp() end},
    }
end

function Console:apps()
    local drive = self.drive
    return ui.column{
        gap = 11,
        ui.panel{style = surface, padding = 15, gap = 7,
            ui.row{align = 'center', gap = 10, icon('trip', 29), ui.label{id = 'trip-status', text = '', font = 'heading'}},
            ui.label{id = 'trip-details', text = '', font = 'caption'},
        },
        action{text = 'Zerar Trip A', icon = 'icons/reset.svg', justify = 'start', height = 52, onClick = function() drive:resetTrip() end},
        action{text = 'Reiniciar percurso', icon = 'icons/navigation.svg', justify = 'start', height = 52, onClick = function()
            drive:startRoute(drive.routeIndex)
            self.home()
        end},
    }
end

local function setting(label, symbol, drive, field)
    return ui.row{
        align = 'center', gap = 11, height = 43,
        icon(symbol, 24),
        ui.toggle{text = label, grow = 1, checked = drive[field], onChange = function(event) drive[field] = event.checked end},
    }
end

function Console:settings()
    local drive = self.drive
    return ui.column{
        gap = 7,
        setting('Modo Eco', 'leaf', drive, 'eco'),
        setting('Assistente de faixa', 'lane', drive, 'laneAssist'),
        setting('Pista molhada', 'traction', drive, 'wet'),
        setting('Pausar condução', 'pause', drive, 'paused'),
        ui.divider{},
        ui.row{
            gap = 9, align = 'center',
            icon('cruise', 25),
            ui.label{id = 'cruise-speed', text = '', font = 'caption', grow = 1},
            action{icon = 'icons/minus.svg', width = 48, accessibilityLabel = 'Reduzir velocidade de cruzeiro', onClick = function() drive:changeCruise(-5) end},
            action{icon = 'icons/plus.svg', width = 48, accessibilityLabel = 'Aumentar velocidade de cruzeiro', onClick = function() drive:changeCruise(5) end},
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
            self:setText('active-route', 'Destino atual · ' .. drive.route.name)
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
            self.gui:set('play', {text = playing and 'Pausar' or 'Reproduzir', icon = playing and 'icons/pause.svg' or 'icons/play.svg'})
            self:setText('transport-status', playing and 'Em reprodução' or 'Pausada')
        end
    elseif page == 'phone' then
        self:updatePhone()
    elseif page == 'apps' then
        self:setText('trip-status', Text.format('Trip A · %.1f km', drive.trip.distance, 0.1))
        self:setText('trip-details', Text.duration(drive.trip.seconds) .. ' de viagem')
    elseif page == 'settings' then
        self:setText('cruise-speed', Text.format('Cruzeiro · %d km/h', drive.cruise, 1))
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
        self:setText('call-status', 'Chamando · ' .. media.contact)
    elseif state == 'connected' then
        local seconds = math.floor(media.callTime)
        local time = string.format('%02d:%02d', seconds // 60, seconds % 60)
        self:setText('call-status', media.contact .. ' · ' .. time)
    else
        self:setText('call-status', 'Selecione um contato')
    end
end

return Console
