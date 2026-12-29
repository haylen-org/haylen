local graphics2d = require('haylen.graphics2d')
local net = require('haylen.net')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local ui = require('haylen.ui')
local Round = require('scenes.round')

-- The first screen. One player hosts the match and the others join it with its address.
local Lobby = {address = 'ws://127.0.0.1:7461', port = 7461}

function Lobby:enter()
    local best = storage.readSlot('best')
    self.gui = ui.mount(ui.column{
        justify = 'center',
        ui.panel{
            width = 760,
            align = 'center',
            gap = 24,
            ui.label{text = 'Haylen Match', font = 'title', align = 'center'},
            ui.label{id = 'best', text = best and string.format('Best round: %d shells', best.shells) or 'No round yet', color = 'textMuted', align = 'center'},
            ui.textField{id = 'address', value = self.address, placeholder = 'Address of the host'},
            ui.button{id = 'host', text = 'Host a match', variant = 'primary', onClick = function() self:host() end},
            ui.button{id = 'join', text = 'Join', onClick = function() self:join(self.gui:get('address').value) end},
        },
    }, {owner = self})
end

function Lobby:host()
    self.server = net.newWebSocketServer({host = '127.0.0.1', port = self.port})
    scene.replace(Round(self.server:addPeer(), true), {effect = 'fade', duration = 0.2})
end

function Lobby:join(address)
    scene.replace(Round(net.connectWebSocket(address):addPeer(), false), {effect = 'fade', duration = 0.2})
end

function Lobby:render()
    graphics2d.beginScreen()
    graphics2d.drawCircle(960, 1400, 700, '#1D5A6B')
end

-- Rounds come back here, so they take the lobby without a circle of modules.
Round.lobby = Lobby

return Lobby
