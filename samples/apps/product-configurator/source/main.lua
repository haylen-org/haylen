-- Haylen Configurator: a made-up lounge chair in a showroom of 3D, which the person turns around and makes their own, with five fabrics, four finishes of the legs and three kinds of arms whose materials the chair swaps at once, notes on the chair that point at its parts, the price that follows every choice and the review of the order, in a calm look of warm paper, ink and clay.
local haylen = require('haylen')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Product = require('product')
local Shell = require('shell')
local Style = require('style')
local Tour = require('tour')

Style.register()
Style.registerSwatches(Product.parts)

-- The interface keeps its size in points on every screen, and a television, seen from the couch, draws it half as large again.
if system.info().deviceKind == 'tv' then
    ui.setScale(1.5)
end
ui.setTheme('showroom')

Shell.start()

if haylen.platform == 'headless' then
    Tour.start()
end
