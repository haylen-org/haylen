-- What the engine reports about the platform, the graphics API, the window, the visible and safe areas, the orientation and the pointer, with fullscreen, the on-screen keyboard, keeping the screen on and a simulated safe area to change, a picture of the screen with its safe area and keyboard, and the window, keyboard and network events as they happen.
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local Test = require('harness.test')

local Window = haylen.class('Window', Test)

Window.code = [[
print(haylen.platform, haylen.graphicsApi, window.orientation(), window.hasPointerDevice(), haylen.appState())
local safe = viewport.safeRect()  -- The visible area minus notches, bars and rounded corners.
window.setFullscreenAsync(true) window.setKeepScreenOnAsync(true) window.setKeyboardVisible(true)
viewport.setSafeAreaSimulation('iphoneNotch')
window.addFullscreen(true, {owner = film}) window.addKeepScreenOn({owner = film})  -- Until the film ends.
events.on('keyboardShown', function(frame) print(frame.y, frame.height) end, {owner = self})
events.on('networkOffline', function() showOffline() end, {owner = self})]]

Window.events = {
    'windowResized', 'windowFocusGained', 'windowFocusLost', 'windowFullscreenChanged', 'windowOrientationChanged', 'windowSafeAreaChanged',
    'keyboardShown', 'keyboardHidden', 'networkOnline', 'networkOffline', 'appActive', 'appInactive', 'appBackground',
}
Window.simulations = {
    {id = 'none', text = 'The device'}, {id = 'iphoneNotch', text = 'iPhone notch'}, {id = 'iphoneDynamicIsland', text = 'iPhone dynamic island'},
    {id = 'ipad', text = 'iPad'}, {id = 'androidGestureBar', text = 'Android gesture bar'}, {id = 'television', text = 'Television'},
}
Window.properties = {
    {'platform', 'Platform'}, {'graphicsApi', 'Graphics API'}, {'version', 'Engine version'}, {'app', 'App'},
    {'framebuffer', 'Framebuffer'}, {'design', 'Design size'}, {'visible', 'Visible area'}, {'safe', 'Safe area'},
    {'orientation', 'Orientation'}, {'pointer', 'Pointer device'}, {'fullscreen', 'Fullscreen'}, {'screenOn', 'Screen kept on'}, {'state', 'App state'},
    {'keyboard', 'On-screen keyboard'}, {'network', 'Network'},
}
Window.preview = '@window-preview'
Window.previewSize = {640, 300}
Window.kept = 30

-- Writes an area in whole design units, the way the layout places things.
function Window.rectText(rect)
    return string.format('%.0f, %.0f, %.0f by %.0f', rect.x, rect.y, rect.width, rect.height)
end

function Window.yesNo(value)
    return value and 'Yes' or 'No'
end

-- Marks a value of the API, such as a platform or an orientation name, as the writing of the project marks reserved words.
function Window.quoted(value)
    return '"' .. tostring(value) .. '"'
end

function Window:enter()
    self.simulation = viewport.safeAreaSimulation()
    self.safeAreaVisible = ui.safeAreaVisible()
    self.fullscreen = window.fullscreen()
    self.screenKeptOn = window.keepScreenOn()
    self.network = 'Online until the platform says otherwise'
    self.lines = {}
    self.logged = 0
    self.previewTarget = graphics.newRenderTarget(Window.previewSize[1], Window.previewSize[2], {filter = 'linear'})
    self.previewCamera = graphics2d.newCamera()
    self.previewCamera.anchor = 'topLeft'
    ui.setImage(Window.preview, self.previewTarget)
    for _, name in ipairs(Window.events) do
        events.on(name, function(value)
            self:record(name, value)
        end, {owner = self})
    end

    local rows = {}
    for index, property in ipairs(Window.properties) do
        rows[index] = ui.row{gap = 16, alignItems = 'start',
            ui.label{text = property[2], color = 'textMuted', width = 300},
            ui.label{id = 'value-' .. property[1], text = '', grow = 1},
        }
    end
    self:frame{
        hint = 'Resize the window, turn the device, open the keyboard or change the network.',
        code = Window.code,
        focus = 'fullscreen',
        controls = {
            ui.toggle{id = 'fullscreen', text = 'Fullscreen', checked = self.fullscreen, onChange = function(event) window.setFullscreenAsync(event.checked) end},
            ui.toggle{id = 'screenOn', text = 'Keep the screen on', checked = self.screenKeptOn, onChange = function(event) window.setKeepScreenOnAsync(event.checked) end},
            ui.toggle{id = 'film', text = 'A film plays and asks for both', onChange = function(event) self:playFilm(event.checked) end},
            ui.button{id = 'showKeyboard', text = 'Show the keyboard', onClick = function() window.setKeyboardVisible(true) end},
            ui.button{id = 'hideKeyboard', text = 'Hide the keyboard', onClick = function() window.setKeyboardVisible(false) end},
            ui.formField{label = 'A text field opens the keyboard too', ui.textField{id = 'typing', placeholder = 'Type here'}},
            ui.formField{label = 'Safe area', ui.combo{id = 'simulation', items = Window.simulations, selected = 'none', onChange = function(event)
                viewport.setSafeAreaSimulation(event.value ~= 'none' and event.value or nil)
            end}},
            ui.toggle{id = 'safeArea', text = 'Show the safe area', checked = self.safeAreaVisible, onChange = function(event) ui.setSafeAreaVisible(event.checked) end},
            ui.label{text = 'Phones, tablets and browsers report the on-screen keyboard and the network, and desktop windows always count as landscape.', color = 'textMuted', font = 'caption'},
        },
        content = {ui.row{grow = 1, gap = 24, align = 'stretch',
            ui.panel{grow = 1, align = 'stretch', gap = 12,
                ui.sectionTitle{text = 'What the engine reports'},
                ui.scroll{grow = 1, height = 0, ui.column{gap = 10, children = rows}},
            },
            ui.column{width = 620, gap = 16, align = 'stretch',
                ui.card{align = 'stretch', gap = 12,
                    ui.row{gap = 16,
                        ui.label{text = 'The screen', font = 'heading', grow = 1},
                        ui.statusIndicator{text = 'Safe', tone = 'success'},
                        ui.statusIndicator{text = 'Unsafe', tone = 'danger'},
                        ui.statusIndicator{text = 'Keyboard', tone = 'warning'},
                    },
                    ui.image{image = Window.preview, height = 230, radius = 12, align = 'stretch'},
                },
                ui.panel{grow = 1, align = 'stretch', gap = 12,
                    ui.sectionTitle{text = 'Events'},
                    ui.row{id = 'eventsEmpty', grow = 1, gap = 16, justify = 'center',
                        ui.icon{image = 'plugins/bell.svg', size = 64, color = 'textMuted'},
                        ui.label{text = 'No event yet. Resize the window, change the safe area or open the keyboard.', color = 'textMuted', maxWidth = 420},
                    },
                    ui.scroll{id = 'eventsScroll', grow = 1, height = 0, focusable = false, visible = false, ui.list{id = 'events', items = {}}},
                },
            },
        }},
    }
    self:showValues()
end

-- A part of the app, such as a film, asks for the whole screen and keeps it on only while it plays. Once its requests end, the window goes back to what the two toggles say.
function Window:playFilm(playing)
    for _, request in ipairs(self.film or {}) do
        request:disconnect()
    end
    self.film = playing and {window.addFullscreen(true, {owner = self}), window.addKeepScreenOn({owner = self})} or nil
end

function Window:exit()
    self:playFilm(false)
    window.setKeyboardVisible(false)
    window.setFullscreenAsync(self.fullscreen)
    window.setKeepScreenOnAsync(self.screenKeptOn)
    viewport.setSafeAreaSimulation(self.simulation)
    ui.setSafeAreaVisible(self.safeAreaVisible)
    ui.removeImage(Window.preview)
    Window.super.exit(self)
end

function Window:record(name, value)
    local detail = 'At frame ' .. haylen.frameIndex() .. '.'
    if type(value) == 'table' then
        if value.x then
            detail = 'The area is ' .. Window.rectText(value) .. '.'
        elseif value.width then
            detail = string.format('The framebuffer is %.0f by %.0f pixels.', value.width, value.height)
        elseif value.fullscreen ~= nil then
            detail = value.fullscreen and 'The window is fullscreen.' or 'The window left fullscreen.'
            self:set('fullscreen', {checked = value.fullscreen})
        elseif value.orientation then
            detail = 'The orientation is "' .. value.orientation .. '".'
        end
    end
    if name == 'keyboardShown' then
        self.keyboard = value
    elseif name == 'keyboardHidden' then
        self.keyboard = nil
    elseif name == 'networkOnline' or name == 'networkOffline' then
        self.network = name == 'networkOnline' and 'Online' or 'Offline'
    end
    self.logged = self.logged + 1
    table.insert(self.lines, 1, {id = 'event-' .. self.logged, text = 'Event "' .. name .. '"', caption = os.date('%H:%M:%S') .. '  ' .. detail})
    self.lines[Window.kept + 1] = nil
    self:set('events', {items = self.lines})
    self:set('eventsEmpty', {visible = false})
    self:set('eventsScroll', {visible = true})
end

function Window:values()
    local width, height = window.framebufferSize()
    local designWidth, designHeight = viewport.designSize()
    local simulation = viewport.safeAreaSimulation()
    return {
        platform = Window.quoted(haylen.platform),
        graphicsApi = Window.quoted(haylen.graphicsApi),
        version = haylen.version,
        app = string.format('%s %s, %s', haylen.config.name, haylen.config.version, haylen.config.identifier),
        framebuffer = string.format('%.0f by %.0f pixels at a scale of %.2f', width, height, window.pixelDensity()),
        design = string.format('%.0f by %.0f, scaling "%s"', designWidth, designHeight, viewport.scaling()),
        visible = Window.rectText(viewport.visibleRect()),
        safe = Window.rectText(viewport.safeRect()) .. (simulation and ', simulating "' .. simulation .. '"' or ''),
        orientation = Window.quoted(window.orientation()),
        pointer = Window.yesNo(window.hasPointerDevice()),
        fullscreen = Window.yesNo(window.fullscreen()),
        screenOn = Window.yesNo(window.keepScreenOn()),
        state = Window.quoted(haylen.appState()),
        keyboard = self.keyboard and 'Shown over ' .. Window.rectText(self.keyboard) or 'Hidden',
        network = self.network,
    }
end

-- Sets the values that changed since the last frame.
function Window:showValues()
    self.shown = self.shown or {}
    for key, value in pairs(self:values()) do
        if self.shown[key] ~= value then
            self.shown[key] = value
            self:set('value-' .. key, {text = value})
        end
    end
end

function Window:update(dt)
    Window.super.update(self, dt)
    self:showValues()
    self:status(string.format('The UI %s the keyboard, and the back button %s.', ui.usingKeyboard() and 'wants' or 'does not want', window.backLeavesApp() and 'leaves the app' or 'stays in the app'))
end

-- The body drawn around the picture of the screen: a phone or a tablet on those platforms or while the safe area simulates one, a television, or a monitor on a stand.
Window.devices = {iphoneNotch = 'phone', iphoneDynamicIsland = 'phone', androidGestureBar = 'phone', ipad = 'tablet', television = 'television'}
Window.platformDevices = {ios = 'phone', android = 'phone', tvos = 'television'}
-- The width of the bezel around the screen of each body, and the room under it for a stand.
Window.bezels = {phone = 12, tablet = 16, television = 6, monitor = 10}
Window.stands = {phone = 0, tablet = 0, television = 14, monitor = 34}
-- The sketch of the frame of a test inside the safe area: the Back button, the code, the title, the region, the code card and the panel, as shares of the safe area.
Window.sketch = {
    {0.03, 0.05, 0.07, 0.07, '#FF39415A'},
    {0.12, 0.065, 0.05, 0.04, '#FF8FB0FF'},
    {0.19, 0.065, 0.24, 0.04, '#FF7A8099'},
    {0.03, 0.17, 0.66, 0.52, '#FF232938'},
    {0.03, 0.72, 0.66, 0.22, '#FF232938'},
    {0.71, 0.17, 0.26, 0.77, '#FF232938'},
}

-- Paints the screen scaled into the picture, inside the body of its device, with what lies outside the safe area in red, a sketch of the frame of a test in the safe area and the keyboard in yellow.
function Window:render()
    Window.super.render(self)
    local size = Window.previewSize
    graphics2d.beginTarget(self.previewTarget, self.previewCamera, {clear = ui.themeColor('raised')})
    local device = Window.devices[viewport.safeAreaSimulation()] or Window.platformDevices[haylen.platform] or 'monitor'
    local bezel, stand = Window.bezels[device], Window.stands[device]
    local visible = viewport.visibleRect()
    local scale = math.min((size[1] - 40 - bezel * 2) / visible.width, (size[2] - 32 - bezel * 2 - stand) / visible.height)
    local width, height = visible.width * scale, visible.height * scale
    local left, top = (size[1] - width) / 2, (size[2] - height - stand) / 2
    local function place(rect)
        return {left + (rect.x - visible.x) * scale, top + (rect.y - visible.y) * scale, rect.width * scale, rect.height * scale}
    end
    self:drawDevice(device, {left, top, width, height}, bezel)
    graphics2d.drawShape({left, top, width, height}, {radius = device == 'phone' and 14 or 4, color = '#FF5A3A44'})

    local safe = place(viewport.safeRect())
    graphics2d.drawShape(safe, {radius = 6, color = '#FF181D26', layer = 1})
    for _, part in ipairs(Window.sketch) do
        graphics2d.drawShape({safe[1] + safe[3] * part[1], safe[2] + safe[4] * part[2], safe[3] * part[3], safe[4] * part[4]}, {radius = 3, color = part[5], layer = 2})
    end
    graphics2d.drawShape(safe, {radius = 6, color = '#00000000', borderWidth = 2, borderColor = Test.green, layer = 3})
    if self.keyboard then
        graphics2d.drawShape(place(self.keyboard), {radius = 6, color = '#E0F2B23A', layer = 4})
    end
end

-- The body of the device around the screen, with the stand of a monitor or the feet of a television under it and the buttons on the side of a phone.
function Window:drawDevice(device, screen, bezel)
    local body = {screen[1] - bezel, screen[2] - bezel, screen[3] + bezel * 2, screen[4] + bezel * 2}
    local color, edge = '#FF0F111A', '#FF39415A'
    local bottom = body[2] + body[4]
    local middle = body[1] + body[3] / 2
    if device == 'monitor' then
        graphics2d.drawShape({middle - body[3] * 0.06, bottom - 2, body[3] * 0.12, 24}, {color = '#FF2C3147'})
        graphics2d.drawShape({middle - body[3] * 0.17, bottom + 20, body[3] * 0.34, 10}, {radius = 5, color = '#FF2C3147', borderWidth = 2, borderColor = edge})
    elseif device == 'television' then
        for _, side in ipairs({0.18, 0.82}) do
            graphics2d.drawShape({body[1] + body[3] * side - 4, bottom - 2, 8, 14}, {radius = 3, color = '#FF2C3147'})
        end
    elseif device == 'phone' then
        local tall = body[4] > body[3]
        local button = tall and {body[1] + body[3] - 2, body[2] + body[4] * 0.2, 5, body[4] * 0.12} or {body[1] + body[3] * 0.7, body[2] - 3, body[3] * 0.1, 5}
        graphics2d.drawShape(button, {radius = 2, color = edge})
    end
    local radius = ({phone = 26, tablet = 22, television = 6, monitor = 12})[device]
    graphics2d.drawShape(body, {radius = radius, color = color, borderWidth = 3, borderColor = edge})
end

return Window
