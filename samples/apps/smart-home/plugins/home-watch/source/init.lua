-- Lua API of the plugin `home-watch`, which an app loads with `require('home-watch')`. The watch app of the plugin asks the app of the phone for the state of the home and to turn devices on and off, and the app shares every change of the home with the watch.
local bridge = require('haylen.bridge')
local json = require('json')

local handle = bridge.plugin('home-watch')
local watch = {}

local kEvents = {failed = true}

-- The state crosses to the watch as two JSON texts, so the native part passes them on without reading them and tells by the text alone whether the face of the watch has something new to show.
function watch.encode(state)
    return {home = json.encode(state.home), glance = json.encode(state.glance)}
end

-- Whether the native part of the plugin runs on this platform, which talks to the watch that the phone pairs with.
function watch.supported()
    return handle.native
end

-- Calls `answer(request)` for every request of the watch until `options.owner` ends, and sends the state that it returns back to the watch. The request is `{id, device, on}`, where `device` is the id of the device to turn on or off, or `nil` when the watch only asks for the state. A request that woke the app waits for the first listener.
function watch.onRequest(answer, options)
    return handle:on('request', function(request)
        local message = watch.encode(answer(request))
        message.id = request.id
        handle:send('answer', message)
    end, options)
end

-- Shares the state of the home, `{home, glance}`, with the watch, which keeps the last one that it got, also while its app does not run.
function watch.share(state)
    handle:send('share', watch.encode(state))
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function watch.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "home-watch" has no event "%s". Its only event is "failed".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return watch
