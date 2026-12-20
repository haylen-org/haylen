-- The app that the Native Demo plugin starts without a window, as a car starts the app of its display, through the service that a test binds on Android and through the launch argument "--hold-engine" on iOS: an autoload that draws a fixed color on the display of the service, loops a sound and hands the plugin a report of what it does four times a second, numbered in order, which the UI tests of Android read through the service. Once a window joins the app, the report shows in a line at the bottom of the window, which the UI tests of iOS read. The report keeps the token of the engine, so a test tells that an activity that comes later joins the same engine.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local demo = require('native-demo')
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local timer = require('haylen.timer')
local ui = require('haylen.ui')
local window = require('haylen.window')

local windowless = {processMode = 'always', display = 'native-demo.service', color = '#FF2A9D8F', attached = 0, detached = 0, reports = 0}

function windowless:start()
    self.token = string.format('%d-%d', os.time(), math.random(1, 1000000000))
    self.startedWithWindow = window.attached()
    self.camera = graphics2d.newCamera()
    self.voice = audio.play(assets.load('audio/ambient/fire-loop.ogg'), {loop = true, processMode = 'always'})

    events.on('displayConnected', function(info)
        self:open(info.display)
    end, {owner = self})
    events.on('windowAttached', function()
        self.attached = self.attached + 1
    end, {owner = self})
    events.on('windowDetached', function()
        self.detached = self.detached + 1
    end, {owner = self})
    timer.every(0.25, function()
        self:report()
    end, {owner = self, processMode = 'always', unscaled = true})

    -- The display may have connected before this autoload started.
    for _, shown in ipairs(display.list()) do
        self:open(shown.id)
    end
end

function windowless:open(id)
    if id == self.display and not self.output then
        self.output = display.open(id, {clearColor = self.color})
    end
end

function windowless:render()
    local output = self.output
    if not output or not output.shown then
        return
    end

    self.camera.x, self.camera.y = output.width / 2, output.height / 2
    graphics2d.beginTarget(output.target, self.camera, {clear = self.color})
end

function windowless:report()
    local output = self.output
    self.reports = self.reports + 1
    self:show()
    demo.engineReportAsync({
        token = self.token,
        sequence = self.reports,
        reason = haylen.launchReason(),
        startedWithWindow = self.startedWithWindow,
        attached = window.attached(),
        attachedEvents = self.attached,
        detachedEvents = self.detached,
        audio = audio.outputState(),
        playing = audio.active(self.voice),
        cursor = audio.cursor(self.voice),
        output = output and output.state or 'none',
        color = self.color,
    })
end

-- The line of the report at the bottom of the window, once the app has one.
function windowless:show()
    if not window.attached() then
        return
    end

    local line = string.format('Windowless start: reason %s, window at start %s, attached %d, detached %d, audio %s, playing %s.', haylen.launchReason(), tostring(self.startedWithWindow), self.attached, self.detached, audio.outputState(), tostring(audio.active(self.voice)))
    if self.gui then
        self.gui:set('report', {text = line})
        return
    end

    self.gui = ui.mount(ui.column{justify = 'end', padding = 16, ui.label{id = 'report', text = line}}, {owner = self, layer = 10})
end

return windowless
