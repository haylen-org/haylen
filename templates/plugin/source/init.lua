-- Lua API of the {{TITLE}} plugin, which an app loads with `require('{{ID}}')`. The native part of each platform, or the engine part where no native part runs, answers its calls and sends its events.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('{{ID}}')
local plugin = {}

-- Sends a message to the native part, which answers with the same message. Returns the promise of a bridge call, whose `await` gives `{message = message}`.
function plugin.echoAsync(message)
    return handle:callAsync('echo', {message = message})
end

-- Calls `listener` with `{message = message}` after every echo until `options.owner` ends, and returns the connection that stops it.
function plugin.onEchoed(listener, options)
    return handle:on('echoed', listener, options)
end

return plugin
