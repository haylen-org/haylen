-- Second display: an output of the app on a display other than the one of the window, which shows a scoreboard that the test draws into its render target every frame, with a preview of the target in the play area, or a GUI on a surface of the output, whose button counts its presses and whose native view of "native-demo" shows in the window of the output, for the pointer and for screen readers. A click on the window of the output drops a ring where it landed, and the events of the output mark the play area as they arrive.
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local SecondDisplay = haylen.class('SecondDisplay', Test)

SecondDisplay.code = "display.requestEveryScreenAsync():await()  -- Every screen of a browser.\nlocal board = display.open(other.id, {clearColor = '#FF000000'})\ncamera.x, camera.y = board.width / 2, board.height / 2\ngraphics2d.beginTarget(board.target, camera, {clear = '#FF14202C'})\ngraphics2d.drawText(nil, 'Score', board.width / 2, board.height / 2)\nevents.on('outputInput', function(info) print(info.type, info.x, info.y) end, {owner = self})\nui.mount(kiosk, {surface = ui.newSurface({output = board})})  -- A GUI on the output instead."
SecondDisplay.ringSeconds = 1.2

function SecondDisplay:enter()
    self.output = nil
    self.kiosk = false
    self.presses = 0
    self.reopening = false
    self.time = 0
    self.rings = {}
    self.heard = {}
    self.boardCamera = graphics2d.newCamera()
    self:frame{
        hint = 'Connect a second display, or attach an external display to the iPad simulator, then open the scoreboard or the GUI on it. Click the scoreboard on a desktop to drop rings, or press the button of the GUI with the mouse or a screen reader.',
        focus = 'open',
        controls = {
            ui.button{id = 'open', text = 'Open on the next display', variant = 'primary', onClick = function() self:open(false) end},
            ui.button{id = 'open-kiosk', text = 'Open a GUI on it', onClick = function() self:open(true) end},
            ui.button{id = 'close', text = 'Close the output', onClick = function() self:closeOutput() end},
            ui.label{id = 'answer', text = '', color = 'textMuted', font = 'caption'},
        },
    }
    if #display.list() < 2 then
        self:notRun('The app sees no display besides the one of its window.')
    end
    if display.unlisted() then
        self:set('answer', {text = 'This browser shows the app only the screen of its window until the person lets it see every screen. Click "Open on the next display" to ask for them.'})
    end
    for _, name in ipairs({'outputShown', 'outputHidden', 'outputResized', 'outputClosed'}) do
        events.on(name, function(info)
            table.insert(self.heard, 1, string.format('%s %s', name, info.ending or (info.width and string.format('%d by %d', info.width, info.height)) or ''))
            self.heard[6] = nil
        end, {owner = self})
    end
    -- UIKit may replace the scene of an external display right after it connects, so the output ends as disconnected and the scoreboard opens again on the display that connects next.
    events.on('outputClosed', function(info)
        if info.output == self.output and info.ending == 'disconnected' then
            self.output = nil
            self.reopening = true
        end
    end, {owner = self})
    events.on('displayConnected', function(info)
        if self.reopening and self.output == nil then
            self.reopening = false
            self:openOn({id = info.display, name = info.name})
        end
    end, {owner = self})
    events.on('outputInput', function(info)
        if info.type == 'mouseDown' and info.output == self.output and not self.kiosk then
            self.rings[#self.rings + 1] = {x = info.x * self.output.pixelDensity, y = info.y * self.output.pixelDensity, age = 0}
        end
    end, {owner = self})
end

-- A browser shows the app every screen only once the person allows it, so a click that the browser hides screens for only asks for them. A browser opens the window of an output only right after a click, and the time the person spends on the prompt uses that click up, so the output opens at the next click. The external display of an iPhone or an iPad of iOS 27 reaches the app through "window.externalDisplays" of the "haylen.json" of the project.
function SecondDisplay:open(kiosk)
    haylen.spawn(function()
        if display.unlisted() then
            local _, message = display.requestEveryScreenAsync():await()
            self:set('answer', {text = message or 'The app sees every display now. Click again to open the output.'})
            return
        end

        local current = display.current().id
        for _, shown in ipairs(display.list()) do
            if shown.id ~= current then
                self:closeOutput()
                self.kiosk = kiosk
                self:openOn(shown)
                return
            end
        end
        self:set('answer', {text = 'Only the display of the window is connected. An external display of an iPad shows up a moment after the first press.'})
    end, {owner = self})
end

function SecondDisplay:openOn(shown)
    self.output = display.open(shown.id, {title = self.kiosk and 'Kiosk' or 'Scoreboard', clearColor = '#FF000000'})
    if self.kiosk then
        self:mountKiosk()
    end
    self:set('answer', {text = string.format('Opening on "%s".', shown.name ~= '' and shown.name or shown.id)})
end

-- The surface takes the size, the scale and the pointer of the output and ends with it, and a platform without native views shows the sentence of the view in its place.
function SecondDisplay:mountKiosk()
    self.presses = 0
    local surface = ui.newSurface({output = self.output, clearColor = '#FF14202C', owner = self})
    self.kioskGui = ui.mount(ui.column{grow = 1, padding = 32, align = 'center', justify = 'center',
        ui.card{width = 520, gap = 16,
            ui.label{text = 'Kiosk', font = 'heading'},
            ui.nativeView{id = 'island', plugin = 'native-demo', view = 'video', height = 200, align = 'stretch', style = {radius = 16},
                ui.label{text = 'Waiting for the view', color = 'textMuted'},
            },
            ui.button{id = 'press', text = 'Press on this display', variant = 'primary', align = 'stretch', onClick = function() self:pressKiosk() end},
            ui.label{id = 'count', text = 'Pressed 0 times'},
        },
    }, {surface = surface})
end

function SecondDisplay:pressKiosk()
    self.presses = self.presses + 1
    self.kioskGui:set('count', {text = string.format('Pressed %d %s', self.presses, self.presses == 1 and 'time' or 'times')})
end

function SecondDisplay:closeOutput()
    self.reopening = false
    if self.output then
        self.output:close()
        self.output = nil
    end
end

function SecondDisplay:exit()
    self:closeOutput()
    SecondDisplay.super.exit(self)
end

function SecondDisplay:update(dt)
    SecondDisplay.super.update(self, dt)
    self.time = self.time + dt
    for index = #self.rings, 1, -1 do
        local ring = self.rings[index]
        ring.age = ring.age + dt
        if ring.age > SecondDisplay.ringSeconds then
            table.remove(self.rings, index)
        end
    end
    local output = self.output
    local pressed = output and self.kiosk and string.format(' Its button was pressed %d %s.', self.presses, self.presses == 1 and 'time' or 'times') or ''
    self:status(output and string.format('The output is %s, %d by %d pixels at %gx.%s', output.state, output.width, output.height, output.pixelDensity, pressed) or 'No output is open.')
end

-- The scoreboard counts the seconds and sweeps a light across the display, in the pixels of the target.
function SecondDisplay:drawBoard(width, height, scale)
    graphics2d.drawRect({0, 0, width, height}, '#FF14202C')
    local sweep = (self.time * 0.25 % 1) * width
    graphics2d.drawRect({sweep - 40 * scale, 0, 80 * scale, height}, '#3F8FB0FF')
    graphics2d.drawText(nil, 'Scoreboard', width / 2, height * 0.3, {size = 72 * scale, color = Test.ink, anchor = {0.5, 0.5}})
    graphics2d.drawText(nil, string.format('%d', math.floor(self.time)), width / 2, height * 0.58, {size = 220 * scale, color = Test.warm, anchor = {0.5, 0.5}})
    for _, ring in ipairs(self.rings) do
        local grown = ring.age / SecondDisplay.ringSeconds
        graphics2d.drawRing(ring.x, ring.y, (20 + 120 * grown) * scale, 6 * scale, string.format('#%02XF2B23A', math.floor((1 - grown) * 255)))
    end
end

function SecondDisplay:render()
    local output = self.output
    if output and output.shown and not self.kiosk then
        local camera = self.boardCamera
        camera.x, camera.y = output.width / 2, output.height / 2
        graphics2d.beginTarget(output.target, camera, {clear = '#FF14202C'})
        self:drawBoard(output.width, output.height, output.pixelDensity)
    end
    SecondDisplay.super.render(self)
end

-- The play area previews the target as large as it fits, or tells what the output waits for.
function SecondDisplay:draw(area)
    local output = self.output
    if output and output.shown then
        local fit = math.min((area.width - 96) / output.width, (area.height - 200) / output.height)
        local width, height = output.width * fit, output.height * fit
        local x, y = (area.width - width) / 2, 48
        graphics2d.draw(output.target.texture, x, y, {width = width, height = height, pivotX = 0, pivotY = 0, blend = 'premultiplied'})
        graphics2d.drawRectOutline({x, y, width, height}, 2, Test.accent)
    else
        Test.caption(output and string.format('The output is %s.', output.state) or 'Open the scoreboard or the GUI on another display.', area.width / 2, area.height / 2 - 60, {size = 26, color = Test.ink, anchor = {0.5, 0.5}})
    end
    for index, line in ipairs(self.heard) do
        Test.caption(line, 48, area.height - 48 - index * 26 + 26, {color = index == 1 and Test.warm or Test.muted})
    end
end

return SecondDisplay
