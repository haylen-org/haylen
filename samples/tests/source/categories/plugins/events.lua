-- The events `tick` of a native timer that runs every `tickInterval` seconds, and `loaded`, which the native part sent retained when it loaded. This test is the first listener of `loaded` and connects long after the app started, and still receives it.
local haylen = require('haylen')
local m = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local Events = haylen.class('Events', DemoTest)

Events.code = [[
demo.on('loaded', function(payload)
  print(payload.language)
end)
demo.on('tick', function(tick) print(tick.count) end)
demo.setTickingAsync(true)]]

Events.loadedWait = 3
Events.ticksToPass = 3
Events.quietSeconds = 2.5
Events.ticksName = 'The events "tick" arrive every "tickInterval" seconds'
Events.checksWidth = 820

-- The payload of `loaded` outlives the scene, because a retained event reaches only the first listener of its name.
Events.loaded = {}

function Events:enter()
    self.ticking = false
    self.connections = {demo.on('tick', function(payload) self:tick(payload) end)}
    self:frame{
        hint = 'The ticks start when the test opens. Stop them, and start them again.',
        focus = 'ticks',
        controls = {
            ui.button{id = 'ticks', text = 'Start the native ticks', variant = 'primary', onClick = function() self:toggleTicks() end},
            ui.label{text = 'Swift runs a "Timer" on the main run loop, Kotlin posts to the main "Handler", JavaScript uses "setInterval" and the C++ engine part a thread of its own. The native part sent "loaded" retained when it loaded, before any Lua ran, or the engine part as the engine started it, and the bridge kept it for the first listener.', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 20, justify = 'center',
                ui.label{text = 'The native timer', font = 'heading', textAlign = 'center', align = 'stretch'},
                ui.circularProgress{id = 'beat', size = 260, thickness = 18, value = 0, text = '0', align = 'center'},
                ui.label{id = 'beatState', text = 'Stopped. Start the ticks to hear from it.', color = 'textMuted', textAlign = 'center', align = 'stretch'},
            },
        },
    }
    self:listenLoaded()
    self:toggleTicks()
end

function Events:exit()
    for _, connection in ipairs(self.connections) do
        connection:disconnect()
    end
    if self.ticking then
        demo.setTickingAsync(false)
    end
    Events.super.exit(self)
end

function Events:listenLoaded()
    if not self.native then
        return
    end
    local name = 'The event "loaded" reaches a late listener'
    if Events.loaded.payload then
        self:showLoaded(name)
        return
    end

    self.results:set('loaded', 'waiting', name, string.format('Connected %s after the app started.', Events.duration(haylen.elapsed())))
    local connectedAt = haylen.elapsed()
    self.connections[#self.connections + 1] = demo.on('loaded', function(payload)
        Events.loaded.payload = payload
        Events.loaded.connectedAt = connectedAt
        self:showLoaded(name)
    end)
    haylen.spawn(function()
        if not DemoTest.waitFor(function() return Events.loaded.payload ~= nil end, Events.loadedWait) then
            self.results:set('loaded', 'info', name, 'The native part sends it once, when it loads with the process, so it reached an earlier app before this one restarted.')
        end
    end, {owner = self})
end

function Events:showLoaded(name)
    local loaded = Events.loaded
    self.results:set('loaded', 'pass', name, string.format('%s sent "loaded" on "%s" when it loaded, and this listener, which connected %s after the app started, received it because the event was retained.', loaded.payload.language, loaded.payload.platform, Events.duration(loaded.connectedAt)))
end

function Events:toggleTicks()
    self:act(function()
        local enabled = not self.ticking
        local answer, _, failure = demo.setTickingAsync(enabled):await()
        if failure then
            self.results:failure('ticks', Events.ticksName, failure)
            return
        end
        self.ticking = answer.enabled
        self.interval = answer.interval
        self:set('ticks', {text = self.ticking and 'Stop the native ticks' or 'Start the native ticks'})
        self:set('beatState', {text = self.ticking and string.format('Ticking every %s.', Events.seconds(answer.interval)) or 'Stopped. Start the ticks to hear from it.'})
        if self.ticking then
            self.ticks = {}
            self.stoppedAt = nil
            self.results:set('ticks', 'waiting', Events.ticksName, string.format('The native timer ticks every %s.', Events.seconds(answer.interval)))
            self.results:set('stopped', 'info', 'Stopped ticks stay quiet', 'Stop the ticks to check it.')
        else
            self:checkQuiet()
        end
    end)
end

-- The ring fills between two ticks, so it closes as the next one is due.
function Events:update(dt)
    Events.super.update(self, dt)
    local value = 0
    if self.ticking and self.lastTick and self.interval then
        value = math.min(1, (haylen.elapsed() - self.lastTick) / self.interval)
    end
    self:set('beat', {value = value})
end

function Events:tick(payload)
    if not self.ticks then
        return
    end
    self.ticks[#self.ticks + 1] = {count = payload.count, at = haylen.elapsed()}
    self.lastTick = haylen.elapsed()
    self:set('beat', {text = payload.count})
    local beat = self.gui:transform('beat')
    beat.scale = m.vec2(1.12, 1.12)
    tween.to(beat, 0.35, {scale = m.vec2(1, 1)}, {ease = 'backOut', owner = self, overwrite = true})
    local first, last = self.ticks[1], self.ticks[#self.ticks]
    local average = #self.ticks > 1 and (last.at - first.at) / (#self.ticks - 1) or 0
    local state = self.ticking and #self.ticks >= Events.ticksToPass and 'pass' or 'waiting'
    self.results:set('ticks', state, Events.ticksName, string.format('%d %s from %s on the thread "%s", the last with the count %d, %.2f seconds apart on average for an interval of %s.', #self.ticks, #self.ticks == 1 and 'tick' or 'ticks', payload.language, payload.thread, payload.count, average, Events.seconds(self.interval)))
end

-- A number of seconds in words, such as "1 second" or "0.5 seconds".
function Events.seconds(value)
    return string.format('%g %s', value, value == 1 and 'second' or 'seconds')
end

-- A time since the start of the app in words, in seconds under a minute and in minutes and seconds after it.
function Events.duration(seconds)
    if seconds < 60 then
        return string.format('%.1f seconds', seconds)
    end
    local minutes = math.floor(seconds / 60)
    local rest = math.floor(seconds % 60)
    return string.format('%d %s and %d %s', minutes, minutes == 1 and 'minute' or 'minutes', rest, rest == 1 and 'second' or 'seconds')
end

-- Ticks already on their way may still arrive right after the stop, so the quiet time starts at the stop. A start before it is over ends the watch without a result.
function Events:checkQuiet()
    local stoppedAt = haylen.elapsed()
    self.stoppedAt = stoppedAt
    self.results:set('stopped', 'waiting', 'Stopped ticks stay quiet', string.format('Watching for %.1f seconds.', Events.quietSeconds))
    DemoTest.waitFor(function() return self.stoppedAt ~= stoppedAt or haylen.elapsed() - stoppedAt >= Events.quietSeconds end, Events.quietSeconds + 1)
    if self.stoppedAt ~= stoppedAt then
        return
    end

    local late = self.lastTick and self.lastTick > stoppedAt + 0.1
    self.results:set('stopped', late and 'fail' or 'pass', 'Stopped ticks stay quiet', late and 'A tick arrived after the timer stopped.' or string.format('No tick arrived in the %.1f seconds after the timer stopped.', Events.quietSeconds))
end

return Events
