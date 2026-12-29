-- Haylen Lanterns: carry oil over the water of a cove and light its four beacons, while crabs come out of the sand every night.
local assets = require('haylen.assets')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Boot = require('scenes.boot')
local Launch = require('launch')
local Tour = require('tour')
local Voyage = require('scenes.voyage')
local preferences = require('systems.preferences')

assets.defineGroups('preload.json')
input.loadActions(assets.json('input/actions.json'))
ui.loadTheme('ui/theme.json')
ui.setTheme('lanternCove')
preferences.start()

local voyage = Voyage(Launch.read(haylen.launchArguments()))
scene.push(Boot(voyage))
if haylen.platform == 'headless' then
    Tour.start(voyage)
end
