-- Haylen Bolts: a storm drove the robots of a seaside city wild, and its mechanic, with a yellow van and a launcher of bolts, brings its four relays back.
local assets = require('haylen.assets')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Boot = require('scenes.boot')
local Launch = require('launch')
local Streets = require('scenes.streets')
local Tour = require('tour')
local preferences = require('systems.preferences')

assets.defineGroups('preload.json')
input.loadActions(assets.json('input/actions.json'))
ui.loadTheme('ui/theme.json')
ui.setTheme('boltCity')
preferences.start()

local streets = Streets(Launch.read(haylen.launchArguments()), false)
if haylen.platform == 'headless' then
    Tour.start(streets)
end
scene.push(Boot(streets))
