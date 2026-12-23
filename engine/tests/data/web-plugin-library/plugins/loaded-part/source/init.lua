-- Lua API of the plugin of the plugin library check, whose engine part answers its calls.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('loaded-part')
local plugin = {}

-- Returns the promise of `{value = number * 2, frame = <the updates that the engine part counted>}`.
function plugin.doubleAsync(number)
    return handle:callAsync('double', {number = number})
end

return plugin
