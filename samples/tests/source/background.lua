-- The script of an engine that a background task of the system starts without a window, such as the task that the Native Demo plugin starts for the UI tests. It notes in the preferences that it ran and why, and finishes every task that starts, which the line of `harness.background-task` shows once the window of the app comes.
local events = require('haylen.events')
local haylen = require('haylen')
local preferences = require('haylen.preferences')

local Background = {}

function Background.finish(event)
    preferences.set('harness.backgroundTask', {name = event.name, script = 'background.lua'})
    haylen.finishBackgroundTask(event.task)
end

preferences.set('harness.backgroundScript', haylen.launchReason())
events.on('backgroundTaskStarted', Background.finish)

return Background
