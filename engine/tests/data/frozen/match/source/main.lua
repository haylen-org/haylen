local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local Lobby = require('scenes.lobby')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left'}},
    {name = 'leave', type = 'button', bindings = {'key:escape', 'button:east'}},
}})

scene.push(Lobby)

-- With the argument "check" the app plays its own test and quits. It hosts at any free port, so several tests run on one machine.
if haylen.launchArguments()[1] == 'check' then
    Lobby.port = 0
    require('test-person').play(require('checks').play)
end
