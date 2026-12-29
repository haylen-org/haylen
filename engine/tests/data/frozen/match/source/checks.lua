local input = require('haylen.input')
local net = require('haylen.net')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')
local person = require('test-person')
local Lobby = require('scenes.lobby')
local ReplicatedMatch = require('match.replicated-match')

-- The test of the app, which plays it as a person does: it hosts a round, a second player joins it over the network, both walk, and the result of the round stays saved.
local Checks = {}

function Checks.play()
    storage.removeSlot('best')
    person.wait('the lobby', function() return Lobby.gui end)
    person.click(Lobby.gui, 'host')
    local round = person.wait('the round', function()
        local current = scene.top()
        return current ~= Lobby and current.gui and current
    end)

    -- The guest holds the button to the left, which is the number 2.
    local guest = ReplicatedMatch.new(net.connectWebSocket('ws://127.0.0.1:' .. Lobby.server.port):addPeer(), false)
    local pump = timer.every(1 / 60, function() guest:update(1 / 60, 2) end)
    local own = person.wait('the player of the guest', function() return Checks.player(guest, guest.peer.localPlayer) end)
    local start = own.x
    person.wait('the way of the guest to the left', function() return own.x < start - 40 end)

    local host = Checks.player(round.match, round.match.peer.localPlayer)
    local from = host.x
    person.press('right', 0.5)
    person.expect(host.x > from + 40, 'The key does not move the player of the host.')
    person.wait('the host on the screen of the guest', function()
        local seen = Checks.player(guest, round.match.peer.localPlayer)
        return seen and seen.x > from + 40
    end)
    person.expect(round.gui:get('players').text == '2 players', 'The screen does not count two players.')

    person.wait('a wave', function() return round.shells > 0 end)
    pump:cancel()
    guest:close()
    person.wait('the end of the guest', function() return round.count == 1 end)

    person.press('escape')
    person.wait('the way back to the lobby', function() return scene.top() == Lobby end)
    person.expect(storage.readSlot('best').shells == round.shells, 'The best round is not saved.')
end

function Checks.player(match, owner)
    for _, player in pairs(match.players) do
        if player.owner == owner then
            return player
        end
    end
end

return Checks
