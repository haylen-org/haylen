-- The base of every test: the frame with the Back button, the code, the title and the description, the region of the test with the play area the test draws in or its content, the card with the code of the test, an optional panel of controls, a status line and a line of hints with the keys that move around. The play area takes the keyboard, gamepads and remotes while it has the focus, and Tab, the View button or Play/Pause moves the focus to the controls and back. Escape, the B button and the Menu button of a TV remote go back to the test list.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local catalog = require('harness.catalog')
local Pointer = require('harness.pointer')
local code = require('harness.code')
local navigation = require('harness.navigation')

local Test = haylen.class('Test')

Test.panelWidth = 460

-- The panel of controls of a test that names no width grows with the text up to this many times, so its names stay whole while the play area keeps most of the room.
Test.panelGrowth = 1.5

Test.stageColor = '#FF181D26'
Test.statusInterval = 0.2

-- The metatable that every 2D camera shares, which tells the stage camera from a camera of another kind.
Test.stageCameraKind = getmetatable(graphics2d.newCamera())

-- The events of controls the player changes, after which the status shows at once.
Test.controlEvents = {change = true, click = true}

-- The code card shows this many lines of code and scrolls the rest, so the region of every test has the same height.
Test.codeLines = 6
Test.codePadding = {16, 24}
Test.codeLineSpacing = 1.2

-- The largest share that the text size of the system grows the text of the frame around the region by, the header, the code card, the status line and the hints, as the bars of the apps of a system stop growing at the largest sizes. So the region keeps its room on a phone held in landscape while the test inside it grows its text fully.
Test.frameTextScale = 1.5

Test.ink = '#FFE8EAF2'
Test.muted = '#FF7A8099'
Test.line = '#FF2C3147'
Test.surface = '#FF232938'
Test.accent = '#FF8FB0FF'
Test.warm = '#FFF2B23A'
Test.green = '#FF6FDCA0'
Test.red = '#FFFF8A84'
Test.violet = '#FFC9A0FF'

-- The stage camera shows stage-local coordinates, where 0, 0 is the top-left corner of the play area wherever the layout puts it, unless the frame names a `view` to fit. A test keeps `entry`, `camera`, `view`, `gui`, `hasPointer`, `stage`, `area`, `statusTime`, `statusText`, `pendingStatus`, `codeSource`, `codeTheme`, `regionGuis`, `expectations` and `notRunReason` on itself for the harness, so its own fields and methods take other names, and `log`, `status`, `set`, `setCode`, `cancel`, `expect`, `notRun`, `spawn` and `listen` stay the methods of the harness and of scenes, as do the scene hooks such as `load`, `pause`, `resume` and `event`, which the scene system calls.
function Test:init(entry)
    self.entry = entry
    self.statusTime = Test.statusInterval
    self.statusText = ''
    self.regionGuis = {}
    self.expectations = {}
    self.camera = graphics2d.newCamera({anchor = 'topLeft'})
end

-- A test may give the stage a 2D camera of its own under the name `camera`, whose viewport the harness sets in design units, while a camera of another kind there, such as a 3D camera, breaks the frame, so the harness stops it at once with the name to change, on every platform and on the headless player alike.
function Test:checkStageCamera()
    if getmetatable(self.camera) ~= Test.stageCameraKind then
        error('The test ' .. self.entry.code .. ' keeps a camera that is no 2D camera under "camera", the name of the stage camera of the harness. Keep it under another name, such as "eye".', 2)
    end
end

-- Calls `handler(self, event)` for every input of the kinds, such as `'keyDown'`, while the test is the scene on top, until it unloads.
function Test:hearInput(kinds, handler)
    for _, kind in ipairs(kinds) do
        input.on(kind, function(event) handler(self, event) end, {owner = self})
    end
end

-- Mounts the frame. The table `options` takes the `hint`, the `controls` of the panel and its `panelWidth`, `stage = false` for tests without a play area, `content`, nodes that take the place of the play area in a region that scrolls once they are taller than it, `fixed = true` for content that fills the region as it is and scrolls inside itself, such as a long collection, `code`, the Lua code the test runs, shown in a card under the play area or the content, which defaults to the `code` of the class of the test, where a test keeps it so the page that says why a platform cannot run the test shows it too, `play = true` for tests that read the keyboard, gamepads or remotes as game input, which gives the play area the first focus, the id of another control to `focus` first, `pointer`, `true` or the options of a `Pointer`, for tests that point at their play area, which `Test:addPointer` gives them, `actions`, the list of the actions that the test reads as game input, `view`, the width and height of a world centered on the origin that the camera fits into the play area, and `overlay`, nodes such as touch controls drawn over the region, which anchor to it with `anchorTo = 'parent'`.
function Test:frame(options)
    self:checkStageCamera()
    options = options or {}
    if options.pointer then
        self:addPointer(options)
    elseif options.actions then
        self:loadActions({actions = options.actions})
    end
    local entry = self.entry
    navigation.current = entry
    window.setBackLeavesApp(false)

    local stage = options.stage ~= false and not options.content
    self.view = options.view
    if self.view then
        self.camera.anchor = 'center'
    end

    local main = {self:region(stage, options)}
    local source = self.codeSource or options.code or self.code
    if source then
        main[2] = self:codeCard(source)
    end
    local middle = {ui.column{grow = 1, gap = 12, align = 'stretch', children = main}}
    if options.controls then
        local grown = Test.panelWidth * math.max(1, math.min(ui.resolvedTextScale(), Test.panelGrowth))
        middle[2] = ui.panel{id = 'panel', width = options.panelWidth or grown, align = 'stretch', ui.scroll{grow = 1, height = 0, ui.column{gap = 12, alignItems = 'stretch', children = options.controls}}}
    end

    -- The play area keeps the directions for the test, so the way down from Back passes it and reaches the code, while the View button and Tab enter the play area.
    local children = {
        ui.row{gap = 24, alignItems = 'start', maxTextScale = Test.frameTextScale,
            ui.button{id = 'back', text = 'Back', focusDown = stage and source and 'code-scroll' or nil, onClick = function() self:cancel() end},
            ui.column{grow = 1, gap = 4,
                ui.row{gap = 16, minHeight = ui.themeMetric('controlHeight'), children = Test.titleRow(entry)},
                ui.label{text = entry.description, color = 'textMuted'},
            },
        },
        ui.row{grow = 1, gap = 16, children = middle},
        ui.label{id = 'status', text = '', color = 'accentText', wrap = false, minScale = 0.5, minHeight = ui.themeFont('body').lineHeight, maxTextScale = Test.frameTextScale},
        self:footer(options.hint, stage and options.controls ~= nil),
    }
    self.gui = ui.mount(ui.column{id = 'frame', padding = 24, gap = 12, onCancel = function() self:cancel() end, children = children}, {owner = self})
    ui.on('event', function(event)
        if Test.controlEvents[event.name] then
            Test.statusDue(self)
        end
    end, {owner = self})
    self.gui:command(options.focus or (stage and options.play and 'stage') or 'back', 'focus')
    log.info(string.format('[%s] Started.', entry.code))
end

-- Gives the test the pointer of every device under `self.pointer`, which the harness updates once the frame follows the play area and draws from `ui`. The pointer of a test without `play` takes the directions and the accept buttons of the play area, and one with `play` leaves them to the `actions` of the test and keeps the right stick and the right trigger. The hint tells how the pointer moves.
function Test:addPointer(options)
    self.pointer = Pointer(options.pointer ~= true and options.pointer or nil)
    self.hasPointer = true
    local own = options.play
    self:loadActions({actions = Test.joinActions(options.actions, own and Pointer.aimActions or Pointer.actions)})
    options.hint = options.hint .. ' ' .. (own and Pointer.aimHint or Pointer.hint)
    options.play = true
end

-- One list of the actions of two lists, either of which may be missing.
function Test.joinActions(first, second)
    local joined = {}
    table.move(first or {}, 1, #(first or {}), 1, joined)
    table.move(second or {}, 1, #(second or {}), #joined + 1, joined)
    return joined
end

-- The code of the test, the mark of its dimension, which the list of its category shows too, and its title.
function Test.titleRow(entry)
    local nodes = {ui.badge{text = entry.code, tone = 'accent', solid = true}}
    local badge = catalog.badge(entry, entry.category.mixed)
    if badge then
        nodes[2] = ui.badge{text = badge, tone = 'accent'}
    end
    nodes[#nodes + 1] = ui.label{text = entry.title, font = 'heading', grow = 1, style = catalog.titleStyle}
    return nodes
end

-- The region of the test fills the room between the header and the code card: the play area, rounded like the cards around it, with the overlays anchored to it, or the content in a scroll that fills the region and scrolls once the content is taller, or fixed content that fills it and scrolls inside itself, so nothing of the test ever runs under the card.
function Test:region(stage, options)
    local layers = {}
    if stage then
        layers[1] = ui.playArea{id = 'stage', align = 'stretch', radius = ui.themeMetric('panelRadius')}
    elseif options.content and options.fixed then
        layers[1] = ui.column{id = 'content', gap = 12, align = 'stretch', children = options.content}
    elseif options.content then
        layers[1] = ui.scroll{id = 'content', fill = true, align = 'stretch', ui.column{gap = 12, children = options.content}}
    end
    for _, node in ipairs(options.overlay or {}) do
        layers[#layers + 1] = node
    end
    return ui.stack{id = 'region', grow = 1, align = 'stretch', children = layers}
end

-- The card holds the code in the monospace font with the colors of the theme, and keeps the height of its lines whatever the length of the code, which scrolls past them. Code reads from left to right in every language.
function Test:codeCard(source)
    self.codeSource = source
    self.codeTheme = ui.theme()
    local padding = Test.codePadding
    local height = math.ceil(ui.themeFont('monospace').lineHeight * Test.codeLineSpacing * Test.codeLines) + padding[1] * 2
    return ui.card{id = 'code-card', height = height, padding = padding, direction = 'leftToRight', maxTextScale = Test.frameTextScale, ui.scroll{id = 'code-scroll', grow = 1, height = 0, ui.richText{id = 'code', text = code.markup(source), font = 'monospace'}}}
end

-- Shows other code in the card, such as the calls with the values that the controls of the test picked, so the card always matches what the test shows. Code set before the frame of the test exists is the code its card starts with.
function Test:setCode(source)
    if source == self.codeSource then
        return
    end
    self.codeSource = source
    if self.gui then
        self.gui:set('code', {text = code.markup(source)})
    end
end

-- The hint of the test, and the keys that move around the frame, shown the same way in every test.
function Test:footer(hint, switches)
    local keys = {}
    local function add(names, action)
        for _, name in ipairs(names) do
            keys[#keys + 1] = ui.badge{text = name}
        end
        keys[#keys + 1] = ui.label{text = action, font = 'caption', color = 'textMuted', margin = {0, 12, 0, 0}}
    end
    if switches then
        add({'Tab', 'View'}, 'Test and controls')
    end
    add({'Esc', 'B'}, 'Back to the list')
    return ui.row{gap = 24, alignItems = 'start', maxTextScale = Test.frameTextScale,
        ui.label{text = hint or '', font = 'caption', color = 'textMuted', grow = 1},
        ui.row{gap = 6, children = keys},
    }
end

-- Leaves the frame with the action map of the project, and writes the last lines of the checks of the test, which every test keeps in `results`, to the log. Tests that override `exit` call it.
function Test:exit()
    if self.results then
        self.results:flush()
    end
    if navigation.current == self.entry then
        navigation.current = nil
    end
    navigation.useActions(nil)
end

-- Goes back to the test list. Tests that give the cancel buttons a meaning of their own override it.
function Test:cancel()
    navigation.back()
end

-- Whether the automatic run still takes the test through its steps, which keeps the test running past its seconds, such as a 3D stage whose handles wait for their drags.
function Test:isTouring()
    return false
end

-- Tells the automatic run something that the test does by itself and that can go wrong without an error, such as a connection that never opens. The function `check` gets the seconds since the test opened and returns `true` once it happened, or `false` and, when it knows more, a sentence about how far it came. The run asks it in every frame for `seconds` seconds, keeps the test open for as long, and then fails the test with `failure`, the sentence of what did not happen. A test that needs a server of the internet names its address in `server`, so a run on a device that does not reach the server says that the test did not run. A person who opens the test sees nothing of it.
function Test:expect(options)
    self.expectations[#self.expectations + 1] = {failure = options.failure, seconds = options.seconds, server = options.server, check = options.check, elapsed = 0}
end

-- Tells the automatic run that the test could not do what it shows here, with the sentence that says why, such as a server that answers that it is busy or a device without a microphone.
function Test:notRun(reason)
    self.notRunReason = reason
end

-- Loads the action map of the test, which the project keeps with the action that moves the focus between the test and its controls, until the test exits.
function Test:loadActions(actions)
    navigation.useActions(actions)
end

-- Keeps a GUI of the test inside its region, such as a bar or a HUD mounted on its own: the node `id` of the GUI, anchored to the safe area, takes the margins that keep it that far inside the region. A bar with `under` at the bottom of the region leaves the content of the test the room above it, at every text scale and in every direction.
function Test:keepInRegion(gui, id, margin, under)
    self.regionGuis[#self.regionGuis + 1] = {gui = gui, id = id, margin = margin or 0, under = under, placed = nil, height = nil}
end

-- Shows the last status, follows the code card through changes of theme, keeps the GUIs of the test inside its region and follows the play area, calling `resize` with the stage-local area whenever its size changes. Tests call it first from their own update.
function Test:update(dt)
    self:checkStageCamera()
    self.statusTime = self.statusTime + haylen.unscaledDelta()
    if not self.gui then
        return
    end
    if self.pendingStatus and self.statusTime >= Test.statusInterval then
        self:showStatus()
    end
    if self.codeSource and ui.theme() ~= self.codeTheme then
        self.codeTheme = ui.theme()
        self.gui:set('code', {text = code.markup(self.codeSource)})
    end
    self:placeRegionGuis()

    local stage = self.gui:bounds('stage')
    if not stage then
        return
    end
    self.stage = stage
    self.camera.viewport = stage
    if self.view then
        local zoom = math.min(stage.width / self.view[1], stage.height / self.view[2])
        self.camera.zoom = {zoom, zoom}
    end
    if not self.area or self.area.width ~= stage.width or self.area.height ~= stage.height then
        self.area = m.rect2d(0, 0, stage.width, stage.height)
        self:resize(self.area)
    end
    if self.hasPointer then
        self.pointer:update(dt, self)
    end
end

-- The margins of a GUI kept in the region are the distances from the edges of the frame, which fills the safe area, to the edges of the region.
function Test:placeRegionGuis()
    local region = self.gui:bounds('region')
    local frame = self.gui:bounds('frame')
    if not region or not frame or #self.regionGuis == 0 then
        return
    end
    for _, entry in ipairs(self.regionGuis) do
        local margin = entry.margin
        local insets = {region.y - frame.y + margin, frame.x + frame.width - region.x - region.width + margin, frame.y + frame.height - region.y - region.height + margin, region.x - frame.x + margin}
        local key = table.concat(insets, ' ')
        if entry.gui.mounted and entry.placed ~= key then
            entry.placed = key
            entry.gui:set(entry.id, {margin = insets})
        end
        local bar = entry.under and entry.gui:bounds(entry.id)
        if bar and entry.height ~= bar.height then
            entry.height = bar.height
            self.gui:set('content', {margin = {0, 0, bar.height + margin * 2, 0}})
        end
    end
end

function Test:resize(area)
end

-- Paints the screen behind the frame with the background of the theme, which the rounded corners of the play area take too, and draws the stage background and lets the test draw in the coordinates of its camera once the play area has a size.
function Test:render()
    graphics2d.beginScreen({order = -1})
    graphics2d.drawRect(viewport.visibleRect(), ui.themeColor('background'))
    if not self.area then
        return
    end
    graphics2d.beginWorld(self.camera)
    graphics2d.drawRect(graphics2d.canvasBounds(), Test.stageColor, {layer = -1000})
    self:draw(self.area)
end

function Test:draw(area)
end

-- Draws the pointer over what the test drew. Tests with a pointer that override it call it.
function Test:ui()
    if self.hasPointer then
        self.pointer:draw()
    end
end

-- Converts a point of the screen, such as the pointer or a finger, to the coordinates of the stage camera.
function Test:toStage(x, y)
    return self.camera:screenToWorld(x, y)
end

-- Shows a line of live values a few times per second, so the numbers stay readable, and always the last line given, which shows once the interval passes. After a change of a control, by the player or through `set`, the line shows at once, so it never disagrees with the control beside it. An empty line leaves the row of the status empty. The optional `value` travels with its line and becomes `statusValue` once the line shows, so plates drawn on the stage read the numbers of the line that shows.
function Test:status(text, value)
    self.pendingStatus, self.pendingValue = text, value
    if self.statusTime >= Test.statusInterval then
        self:showStatus()
    end
end

function Test:showStatus()
    local text = self.pendingStatus
    self.pendingStatus = nil
    self.statusValue = self.pendingValue
    self.statusTime = 0
    if text ~= self.statusText then
        Test.setNode(self, 'status', {text = text})
    end
end

-- Sets properties of a node of the frame. A text given to the status shows the line, and an empty one leaves its row empty, which keeps its room so the play area never moves.
function Test:set(id, properties)
    Test.setNode(self, id, properties)
end

-- The harness calls it as a function of the class, since a test may give `set` another meaning.
function Test.setNode(test, id, properties)
    if id == 'status' and properties.text then
        test.statusText = properties.text
    elseif id ~= 'status' then
        Test.statusDue(test)
    end
    test.gui:set(id, properties)
end

-- Lets the next line of the status show at once.
function Test.statusDue(test)
    test.statusTime = math.max(test.statusTime, Test.statusInterval)
end

-- Writes a line to the log with the code of the test in front of it.
function Test:log(format, ...)
    log.info(string.format('[%s] ' .. format, self.entry.code, ...))
end

-- Draws a small caption, the way every test labels what it draws. A caption with `wrap = false` stays on one line, which `minScale` shrinks to fit `maxWidth`.
function Test.caption(text, x, y, options)
    options = options or {}
    graphics2d.drawText(nil, text, x, y, {size = options.size or 19, color = options.color or Test.muted, anchor = options.anchor or {0, 0}, maxWidth = options.maxWidth or 0, wrap = options.wrap, minScale = options.minScale, layer = options.layer or 2})
end

return Test
