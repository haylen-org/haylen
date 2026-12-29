-- Lua API of the plugin `native-watch`, which an app loads with `require('native-watch')`. The watch app of the plugin asks the iPhone app a question, which reaches Lua as the event `message` and whose answer goes back to the watch.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('native-watch')
local watch = {}

local kEvents = {answerFailed = true}

-- Whether the native part of the plugin runs on this platform, which only iPhones load.
function watch.supported()
    return handle.native
end

-- Calls `answer(text)` for every question of the watch app, until `options.owner` ends, and sends the text it returns back to the watch. A question that woke the app waits for the first listener, and one that `answer` leaves unanswered gets a sentence from the native part after a bound.
function watch.onMessage(answer, options)
    return handle:on('message', function(message)
        handle:callAsync('reply', {id = message.id, text = answer(message.text)})
    end, options)
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function watch.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "native-watch" has no event "%s". Its only event is "answerFailed".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return watch
