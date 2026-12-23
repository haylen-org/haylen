-- The app of the plugin check of the web: its plugin requires a feature that the permissions policy of the page refuses and one that the policy does not govern, fails a call with an error of the page and one with a result that JSON cannot carry, answers a call through the web module of the plugin it depends on, runs the script of its SDK, forwards the push messages of the service worker of the site, refuses a call that comes without an input of the person and answers it after the key G, and sends events before the app starts, while `haylen engine test --target web` reads what the page answered.
local async = require('async')
local log = require('haylen.log')
local plugin = require('page-plugin')
local bridge = require('haylen.bridge')
local input = require('haylen.input')
local scene = require('haylen.scene')

local PluginCheck = {}

-- Logs what the page answered to the call that needs an input of the person.
function PluginCheck.press(when)
    async.spawn(function()
        local answer, message, failure = plugin.press():await()
        log.info(string.format('The call %s %s.', when, answer and 'answered' or string.format('failed with the code "%s": %s', tostring(failure.code), message)))
    end)
end

local samples = {}
bridge.on('page-plugin.sample', function(batch) for _, payload in ipairs(batch) do samples[#samples + 1] = payload.index end end)

async.spawn(function()
    local answer = plugin.check({'camera', 'web-share'}):await()
    log.info('The plugin check found these features missing: ' .. table.concat(answer.missing, ', ') .. '.')

    local _, _, failure = plugin.fail():await()
    log.info(string.format('The error of the page failed with the code "%s" and the type "%s".', tostring(failure.code), tostring(failure.data and failure.data.type)))

    local _, _, unwritable = plugin.unwritable():await()
    log.info(string.format('The result that JSON cannot carry failed with the code "%s" and the type "%s".', tostring(unwritable.code), tostring(unwritable.data and unwritable.data.type)))

    local answer = plugin.dependency('Hello'):await()
    log.info('The dependency answered: ' .. answer.text)
    log.info(string.format('The app heard %d samples sent before it started, from %d to %d.', #samples, samples[1] or -1, samples[#samples] or -1))

    log.info(string.format('The script of the SDK ran %d times.', plugin.sdk():await().runs))
    PluginCheck.press('without an input of the person')

    bridge.on('page-plugin.pushed', function(push) log.info(string.format('The app heard the push message "%s".', push.text)) end)
    plugin.followPushes():await()
    log.info('The app waits for push messages.')
end)

scene.push({
    update = function()
        if input.keyPressed('g') then
            PluginCheck.press('after a key of the person')
        end
    end,
})
