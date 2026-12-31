-- The line at the top of the window that tells the UI tests how the background task of the Native Demo plugin ran: the reason that "source/background.lua" ran for, the script that finished the task and what the system heard, once the plugin reports it. An app that starts while the task lasts finishes it itself, as an app that the window started again before its background script heard the task does, or whose window came before the background script ran, which then never runs.
local demo = require('native-demo')
local events = require('haylen.events')
local haylen = require('haylen')
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

local backgroundTask = {processMode = 'always'}

function backgroundTask:start()
    events.on('backgroundTaskStarted', function(event)
        preferences.set('harness.backgroundTask', {name = event.name, script = 'main.lua'})
        event.task:finish()
    end, {owner = self})
    demo.on('backgroundTaskFinished', function(result)
        self:show(result)
    end, {owner = self})
end

function backgroundTask:show(result)
    local finished = preferences.get('harness.backgroundTask', {name = result.name, script = 'no script'})
    local reason = preferences.get('harness.backgroundScript')
    local ran = reason and 'background.lua ran for ' .. reason or 'the window came before background.lua'
    local line = string.format('Background task %s: %s, %s finished it, the system heard %s.', finished.name, ran, finished.script, result.succeeded and 'success' or 'failure')
    preferences.remove('harness.backgroundScript')
    if self.gui then
        self.gui:set('report', {text = line})
        return
    end

    self.gui = ui.mount(ui.column{justify = 'start', padding = 16, ui.label{id = 'report', text = line}}, {owner = self, layer = 10})
end

return backgroundTask
