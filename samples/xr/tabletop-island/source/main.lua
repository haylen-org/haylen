-- Haylen Atoll: a small living island on a table, which a person shapes with their hands in a headset, on their own table or on a flat screen with the mouse, a finger, the keyboard, a gamepad or a remote.
local haylen = require('haylen')
local scene = require('haylen.scene')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Atoll = require('atoll')
local Screen = require('hands.screen')
local Style = require('style')
local Visit = require('hands.visit')

Style.register()

-- The interface keeps its size in points on every screen, and a television, seen from the couch, draws it half as large again.
if system.info().deviceKind == 'tv' then
    ui.setScale(1.5)
end
ui.setTheme('atoll')

Screen.defineActions()
Visit.defineActions()
scene.push(Atoll)

if haylen.platform == 'headless' then
    require('tour').start(Atoll)
end
