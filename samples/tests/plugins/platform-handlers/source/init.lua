-- Lua API of the plugin `platform-handlers`. Suspending Kotlin and a throwing Java handler answer its methods on Android, async Swift on Apple platforms and JavaScript on the web. The tests load it with `require('platform-handlers')`.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('platform-handlers')
local platformHandlers = {}

local kEvents = {cancelled = true}

-- Answers `{greeting, language}` a moment later.
function platformHandlers.greetAsync(name)
    return handle:callAsync('greet', {name = name})
end

-- Fails with the code `refused` and the data `{reason = 'requested'}`.
function platformHandlers.refuseAsync()
    return handle:callAsync('refuse')
end

-- Throws in the handler, which fails the call with the code `exception` instead of crashing the app.
function platformHandlers.explodeAsync()
    return handle:callAsync('explode')
end

-- Never answers by itself. When the app cancels the call or its timeout passes, the handler stops and sends `cancelled`.
function platformHandlers.slowAsync(options)
    return handle:callAsync('slow', nil, options)
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function platformHandlers.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "platform-handlers" has no event "%s". Its only event is "cancelled".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return platformHandlers
