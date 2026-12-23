-- Lua API of the plugin of the plugin check, which asks the web part what the context of a web module gives a plugin.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('page-plugin')
local plugin = {}

-- Returns the promise of a bridge call, whose `await` gives `{missing}` with the features of the permissions policy that the page lacks.
function plugin.check(features)
    return handle:callAsync('check', {features = features})
end

-- Returns the promise of a bridge call that fails with the error of the page that the web part throws.
function plugin.fail()
    return handle:callAsync('fail')
end

-- Returns the promise of a bridge call that fails, because the web part answers with a result that JSON cannot carry.
function plugin.unwritable()
    return handle:callAsync('unwritable')
end

-- Returns the promise of a bridge call, whose `await` gives `{text}` with the text that the web module of the plugin it depends on wrote.
function plugin.dependency(text)
    return handle:callAsync('dependency', {text = text})
end

-- Returns the promise of a bridge call, whose `await` gives `{runs}` with how many times the script of the SDK of the plugin ran in the page.
function plugin.sdk()
    return handle:callAsync('sdk')
end

-- Returns the promise of a bridge call that the page answers only shortly after an input of the person.
function plugin.press()
    return handle:callAsync('press')
end

-- Returns the promise of a bridge call that resolves once the service worker of the site is active, after which each push message arrives as the event `page-plugin.pushed` with its `text`.
function plugin.followPushes()
    return handle:callAsync('followPushes')
end

return plugin
