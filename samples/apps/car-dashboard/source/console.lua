local haylen = require('haylen')
local ui = require('haylen.ui')

local Drive = require('drive')
local Media = require('media')
local Text = require('text')

local Console = haylen.class('DashboardConsole', ui.Screen)

Console.titles = {navigation = 'Navegação', music = 'Música', phone = 'Telefone', apps = 'Apps', settings = 'Configurações'}

function Console:init(page, drive, map, media)
    self.page, self.drive, self.map, self.media = page, drive, map, media
end

function Console:build()
    local content = self[self.page](self)
    return ui.column{
        gap = 16,
        padding = 26,
        ui.row{
            align = 'center',
            ui.label{text = Console.titles[self.page], font = 'title', grow = 1},
            ui.button{text = 'Fechar', variant = 'toolbar', onClick = function() self.presentation:dismiss() end},
        },
        content,
    }
end

function Console:navigation()
    local drive = self.drive
    local options = {}
    for index, route in ipairs(Drive.routes) do
        options[index] = ui.button{
            id = 'route-' .. index,
            text = route.name,
            align = 'stretch',
            variant = index == drive.routeIndex and 'primary' or 'default',
            onClick = function()
                drive:startRoute(index)
                self.presentation:dismiss()
            end,
        }
    end
    return ui.column{
        gap = 10,
        ui.label{text = 'Escolha o destino de uma rota simulada.', font = 'body'},
        ui.column{gap = 9, table.unpack(options)},
    }
end

function Console:music()
    local media = self.media
    return ui.column{
        gap = 14,
        ui.label{id = 'track', text = Media.tracks[media.index].name, font = 'heading'},
        ui.label{text = 'Faixas locais', font = 'caption'},
        ui.row{
            gap = 10,
            ui.button{text = 'Anterior', onClick = function() media:changeTrack(-1) end},
            ui.button{id = 'play', text = 'Reproduzir', variant = 'primary', onClick = function() media:toggleMusic() end},
            ui.button{text = 'Próxima', onClick = function() media:changeTrack(1) end},
        },
        ui.label{text = 'Volume', font = 'caption'},
        ui.slider{id = 'volume', min = 0, max = 1, value = media.volume, step = 0.05, align = 'stretch', accessibilityLabel = 'Volume', onChange = function(event) media:setVolume(event.value) end},
    }
end

function Console:phone()
    local media = self.media
    local contacts = {}
    for index, contact in ipairs(Media.contacts) do
        contacts[index] = ui.button{id = 'call-' .. index, text = 'Ligar para ' .. contact, align = 'stretch', onClick = function() media:dial(contact) end}
    end
    return ui.column{
        gap = 10,
        ui.label{text = 'Chamadas de demonstração', font = 'caption'},
        ui.label{id = 'call-status', text = 'Selecione um contato', font = 'heading'},
        ui.column{gap = 8, table.unpack(contacts)},
        ui.button{id = 'hang-up', text = 'Encerrar chamada', variant = 'destructive', enabled = false, onClick = function() media:hangUp() end},
    }
end

function Console:apps()
    local drive = self.drive
    return ui.column{
        gap = 12,
        ui.label{text = 'Viagem e veículo', font = 'heading'},
        ui.label{id = 'trip-status', text = '', font = 'body'},
        ui.button{text = 'Zerar Trip A', onClick = function() drive:resetTrip() end},
        ui.button{text = 'Reiniciar percurso', onClick = function()
            drive:startRoute(drive.routeIndex)
            self.presentation:dismiss()
        end},
    }
end

function Console:settings()
    local drive = self.drive
    return ui.column{
        gap = 12,
        ui.toggle{text = 'Modo Eco', checked = drive.eco, onChange = function(event) drive.eco = event.checked end},
        ui.toggle{text = 'Assistente de faixa', checked = drive.laneAssist, onChange = function(event) drive.laneAssist = event.checked end},
        ui.toggle{text = 'Pista molhada', checked = drive.wet, onChange = function(event) drive.wet = event.checked end},
        ui.toggle{text = 'Pausar condução', checked = drive.paused, onChange = function(event) drive.paused = event.checked end},
        ui.row{
            gap = 12, align = 'center',
            ui.label{id = 'cruise-speed', text = '', font = 'caption', grow = 1},
            ui.button{text = '−', accessibilityLabel = 'Reduzir velocidade de cruzeiro', onClick = function() drive:changeCruise(-5) end},
            ui.button{text = '+', accessibilityLabel = 'Aumentar velocidade de cruzeiro', onClick = function() drive:changeCruise(5) end},
        },
    }
end

function Console:setText(id, text)
    self.labels = self.labels or {}
    if self.labels[id] ~= text then
        self.labels[id] = text
        self.gui:set(id, {text = text})
    end
end

function Console:update()
    local page, media, drive = self.page, self.media, self.drive
    if page == 'music' then
        self:setText('track', Media.tracks[media.index].name)
        self:setText('play', media:playing() and 'Pausar' or 'Reproduzir')
    elseif page == 'phone' then
        self:updatePhone()
    elseif page == 'apps' then
        self:setText('trip-status', Text.format('Trip A · %.1f km', drive.trip.distance, 0.1))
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
