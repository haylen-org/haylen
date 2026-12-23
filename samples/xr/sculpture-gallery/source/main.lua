-- Haylen Gallery: a hall with four sculptures that move, which a person visits in a headset with controllers or bare hands, brings into their own room where the device shows it around them, or walks through on a flat screen with the mouse, a finger, the keyboard, a gamepad or a remote.
local haylen = require('haylen')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Shell = require('shell')
local Style = require('style')
local Tour = require('tour')

Style.register()

-- The interface keeps its size in points on every screen, and a television, seen from the couch, draws it half as large again.
if system.info().deviceKind == 'tv' then
    ui.setScale(1.5)
end
ui.setTheme('gallery')

Shell.start()

if haylen.platform == 'headless' then
    Tour.start()
end
