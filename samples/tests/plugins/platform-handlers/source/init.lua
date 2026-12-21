-- Lua API of the plugin `platform-handlers`. Suspending Kotlin and a throwing Java handler answer its methods on Android, async Swift on Apple platforms and JavaScript on the web. The tests load it with `require('platform-handlers')`.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('platform-handlers')
local platformHandlers = {}

-- Answers `{greeting, language}` a moment later.
function platformHandlers.greet(name)
    return handle:callAsync('greet', {name = name})
end

-- Fails with the code `refused` and the data `{reason = 'requested'}`.
function platformHandlers.refuse()
    return handle:callAsync('refuse')
end

-- Throws in the handler, which fails the call with the code `exception` instead of crashing the app.
function platformHandlers.explode()
    return handle:callAsync('explode')
end

-- Never answers by itself. When the app cancels the call or its timeout passes, the handler stops and sends `cancelled`.
function platformHandlers.slow(options)
    return handle:callAsync('slow', nil, options)
end

-- Calls `listener` with `{language}` whenever a slow handler stopped.
function platformHandlers.onCancelled(listener)
    return handle:on('cancelled', listener)
end

return platformHandlers
