local scene = require('haylen.scene')
local system = require('haylen.system')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Style = require('style')

-- A television shows the panel as wide as a tablet does, whatever number of points it reports, so its text reads from the sofa.
if system.info().deviceKind == 'tv' then
    ui.setScale(window.framebufferSize() / window.pixelDensity() / 1080)
end

Style.registerTheme()
for _, kind in ipairs({'dial', 'week', 'sun-path', 'load-bar', 'blinds'}) do
    require('kinds.' .. kind).register()
end
scene.push(require('scenes.wall')())
