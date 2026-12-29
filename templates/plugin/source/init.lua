-- Lua API of the {{TITLE}} plugin, which an app loads with `require('{{ID}}')`. The native part of each platform, or the engine part where no native part runs, answers its calls and sends its events.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('{{ID}}')
local plugin = {}

local kEvents = {echoed = true}

-- Sends a message to the native part, which answers with the same message. Returns the promise of a bridge call, whose `await` gives `{message = message}`.
function plugin.echoAsync(message)
    return handle:callAsync('echo', {message = message})
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The event `echoed` comes after every echo with `{message = message}`.
function plugin.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "{{ID}}" has no event "%s". Its only event is "echoed".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return plugin
