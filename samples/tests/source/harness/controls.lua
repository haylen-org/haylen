-- The hands of the automatic run on the headless platform, which the launch argument `--controls` asks for: once the time of a test passed, a virtual gamepad uses every control that its GUIs show, one after the other, and then every action of its action map, the way a person who tries everything would. It presses buttons, flips switches both ways, takes each choice of a combo, moves sliders to both ends and types into fields. It finds the controls through the tree of screen readers, so a control that a press brings, such as those of a dialog, gets its turn too.
local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Controls = haylen.class('Controls')

-- How many frames a button stays down, how many pass after each use, so a dialog that it opened has moved in and takes the next press, and how many a scene that covers the test may take to come and go.
Controls.holdFrames = 3
Controls.restFrames = 16
Controls.coverFrames = 45

-- The longest that the scene of a test may load, and how often the run opens a test again before it gives it up.
Controls.loadFrames = 1200
Controls.mostOpens = 40

-- How many frames pass before a control that did not answer is used again, and the most dialogs that the run closes in one test.
Controls.againFrames = 20
Controls.mostDialogs = 30

-- The longest that a slider moves toward one end, and how many frames without a change tell that it arrived.
Controls.slideFrames = 150
Controls.stillFrames = 25

-- The most controls that the run uses in one test, so a test whose controls change their names at every press still ends, and the most choices that it takes of one combo.
Controls.most = 150
Controls.mostChoices = 12

-- The texts that go into a field one after the other: words, a number and nothing.
Controls.texts = {'Ana Lee', '12', ''}

-- The scenes under the test, which is the progress screen of the run.
Controls.depth = 2

Controls.pressedRoles = {button = true, checkBox = true, switch = true, radioButton = true, tab = true, slider = true, textField = true, comboBox = true, menuItem = true, link = true}

-- The events of a node that tell only of the focus, so they are no answer to a press.
Controls.quietEvents = {focus = true, blur = true, layout = true, enterView = true, leaveView = true}

-- The states of a scene that is not on the stack yet, and those of one that left it.
Controls.comingStates = {created = true, loading = true, loaded = true, entering = true}
Controls.endedStates = {exiting = true, exited = true, unloaded = true}

-- The actions of the project itself, which leave the test or its play area.
Controls.ownActions = {uiFocus = true, leaveCovered = true}

-- The lists of bindings of an action with what each one pushes a source of the action to.
Controls.pushes = {
    {list = 'bindings', value = 1, vector = {1, 0}},
    {list = 'positive', value = 1, vector = {0, 0}},
    {list = 'negative', value = -1, vector = {0, 0}},
    {list = 'up', value = 1, vector = {0, -1}},
    {list = 'down', value = 1, vector = {0, 1}},
    {list = 'left', value = 1, vector = {-1, 0}},
    {list = 'right', value = 1, vector = {1, 0}},
}

Controls.stickMoves = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}

-- Takes a test of the catalog. The list `skipped` on the class of a test names the controls that the run leaves out, such as a button that starts another app or raises the error that the test is about, and `writesLog = true` tells that the controls of a test write warnings to the log on purpose.
function Controls:init(test)
    self.test = test
    self.used = {}
    self.count = 0
    self.answers = 0
    self.closed = 0
    self.opens = 0
    self.current = 'no control yet'
    self.actions = 0
    self.actionsUsed = {}
    self.skipped = {Back = true}
    local class = require(test.module)
    self.writesLog = class.writesLog == true
    for _, label in ipairs(class.skipped or {}) do
        self.skipped[label] = true
    end
end

-- Starts on a scene of the test, or goes on where a scene of it ended, and calls `done(finished)` once nothing is left to use, or with `false` once a control left the test.
function Controls:start(current, done)
    self.scene = current
    self.pad = self.pad or input.addGamepad({name = 'Automatic Run', owner = self})
    self.listener = self.listener or ui.on('event', function(event)
        self.answers = self.answers + (Controls.quietEvents[event.name] and 0 or 1)
    end, {owner = self})
    accessibility.setTreeEnabled(true)
    local steps = coroutine.create(function() return self:run() end)
    self.timer = timer.every(0, function()
        local ok, result = coroutine.resume(steps)
        if not ok then
            self:stop()
            error(debug.traceback(steps, result), 0)
        end
        if coroutine.status(steps) == 'dead' then
            self:stop()
            done(result)
        end
    end, {processMode = 'always', unscaled = true})
end

function Controls:stop()
    if self.timer then
        self.timer:cancel()
        self.timer = nil
    end
    self.pad:write({})
end

-- Ends the gamepad once the run leaves the test.
function Controls:finish()
    self:stop()
    self.pad:remove()
    self.pad = nil
    self.listener:disconnect()
    accessibility.setTreeEnabled(false)
    if self.count > 0 or self.actions > 0 then
        log.info(string.format('[%s] Used %d controls and %d actions.', self.test.code, self.count, self.actions))
    end
end

function Controls.rest(frames)
    for _ = 1, frames or Controls.restFrames do
        coroutine.yield()
    end
end

function Controls:run()
    for _ = 1, Controls.loadFrames do
        if not Controls.comingStates[scene.state(self.scene)] then
            break
        end
        coroutine.yield()
    end
    Controls.rest()
    while self.count < Controls.most do
        if self:hasLeft() then
            return false
        end
        local element, key, name = self:nextElement()
        if element then
            self.used[key] = true
            self.count = self.count + 1
            self.current = name
            self:useAnswered(element)
        elseif self:closeDialog() then
            Controls.rest()
        elseif scene.top() ~= self.scene then
            scene.popTo(Controls.depth)
            Controls.rest(Controls.coverFrames)
        else
            break
        end
    end
    if self.count >= Controls.most then
        log.info(string.format('[%s] The run stopped after %d controls and leaves the rest of them out.', self.test.code, Controls.most))
    end
    return self:useActions()
end

-- Whether the scene of the test ended, after the time that a scene over it takes to come and go.
function Controls:hasLeft()
    for _ = 1, Controls.coverFrames do
        if not scene.transitioning() then
            break
        end
        coroutine.yield()
    end
    return Controls.endedStates[scene.state(self.scene)] == true
end

-- Returns the next control that the run did not use, with its key and its name for people. Two controls with one label take their place among them as part of the key, and digits do not count, so a counter on a button makes no new control of it.
function Controls:nextElement()
    local places = {}
    for _, element in ipairs(accessibility.elements()) do
        if Controls.pressedRoles[element.role] and not element.disabled and not self.skipped[element.label] then
            local base = element.role .. ' ' .. element.label:gsub('%d+', '#')
            places[base] = (places[base] or 0) + 1
            local key = base .. ' ' .. places[base]
            if not self.used[key] then
                return element, key, string.format('the %s "%s"', element.role, element.label)
            end
        end
    end
    return nil
end

-- Uses a control, and once more when nothing answered, so the log tells a control that lost its first press from one that never answers. An event of a node is an answer, and so is a change of what the GUIs show, such as a popup that opens without an event. The choice that already holds, a touch control and a row that takes no focus have nothing to answer.
function Controls:useAnswered(element)
    local answers, shown, size = self.answers, Controls.describe()
    self:use(element)
    Controls.rest()
    local now, grown = Controls.describe()
    self.opened = self.opened or (element.role == 'button' and grown > size and accessibility.focused() ~= element.id)
    if self.answers > answers or now ~= shown or not self.reached or element.selected or element.checked then
        return
    end

    Controls.rest(Controls.againFrames)
    local again = Controls.find(element.id)
    if again and not again.disabled then
        self:use(again)
        Controls.rest()
    end
    log.info(string.format(self.answers > answers and '[%s] Only the second press reached %s.' or '[%s] Nothing answered %s.', self.test.code, self.current))
end

-- Closes a dialog whose controls the run used all, as the back button does, or with its first button when it asks for an answer. Returns whether there was one, a bounded number of times for each test.
function Controls:closeDialog()
    local open, button = false, nil
    for _, element in ipairs(accessibility.elements()) do
        if element.role == 'dialog' then
            open = true
        elseif open and element.role == 'button' and not element.disabled then
            button = button or element
        end
    end
    if not open or self.closed >= Controls.mostDialogs then
        return false
    end

    self.closed = self.closed + 1
    self.current = 'the back button in a dialog'
    self:press('east')
    Controls.rest(Controls.againFrames)
    if button and Controls.find(button.id) then
        self:use(button)
    end
    return true
end

-- What the GUIs show besides the focus, as one text, and how many elements they have.
function Controls.describe()
    local parts = {}
    for index, element in ipairs(accessibility.elements()) do
        parts[index] = string.format('%d %s %s %s %s %s', element.id, element.label, element.value, element.checked, element.selected, element.expanded)
    end
    return table.concat(parts, '\n'), #parts
end

-- Moves the focus to a control, out of the popup that a button opened, which keeps the focus until the back button closes it. Returns whether the focus arrived.
function Controls:focus(element)
    accessibility.perform(element.id, 'focus')
    Controls.rest(4)
    if accessibility.focused() == element.id or not self.opened or element.role == 'radioButton' then
        return accessibility.focused() == element.id
    end

    self.opened = false
    self:press('east')
    Controls.rest()
    accessibility.perform(element.id, 'focus')
    Controls.rest(4)
    return accessibility.focused() == element.id
end

function Controls.find(id)
    for _, element in ipairs(accessibility.elements()) do
        if element.id == id then
            return element
        end
    end
    return nil
end

function Controls:use(element)
    self.reached = self:focus(element)
    if not self.reached then
        -- A control of a group that takes the focus as one, such as a choice of a segmented control, and a touch control still answer a press.
        accessibility.perform(element.id, 'activate')
        return
    end

    if element.role == 'slider' then
        self:slide(element, 'dpadLeft')
        self:slide(element, 'dpadRight')
    elseif element.role == 'textField' then
        self:type(element)
    elseif element.role == 'comboBox' then
        self:choose(element)
    elseif element.role == 'switch' or element.role == 'checkBox' then
        self:press('south')
        Controls.rest()
        self:press('south')
    else
        self:press('south')
    end
end

function Controls:press(button, frames)
    self.pad:write({buttons = {[button] = true}})
    Controls.rest(frames or Controls.holdFrames)
    self.pad:write({})
    Controls.rest(Controls.holdFrames)
end

-- Holds a direction until the value of the slider stays, or until the focus went elsewhere.
function Controls:slide(element, direction)
    local value, still = element.value, 0
    self.pad:write({buttons = {[direction] = true}})
    for _ = 1, Controls.slideFrames do
        coroutine.yield()
        local now = Controls.find(element.id)
        if not now or accessibility.focused() ~= element.id then
            break
        end
        still = now.value == value and still + 1 or 0
        value = now.value
        if still >= Controls.stillFrames then
            break
        end
    end
    self.pad:write({})
    Controls.rest()
end

-- Opens the field as the accept button does, and changes its text while it edits. An editor of documents takes its text from the keys alone, so the run only opens it.
function Controls:type(element)
    self:press('south')
    local replaces = false
    for _, action in ipairs(element.actions) do
        replaces = replaces or action == 'replaceText'
    end
    if not replaces then
        self.reached = false
        return
    end
    for _, text in ipairs(Controls.texts) do
        local now = Controls.find(element.id)
        if not now then
            return
        end
        accessibility.perform(element.id, 'replaceText', {selectionStart = 0, selectionEnd = now.text and now.text.characters or 0, text = text})
        Controls.rest()
    end
end

-- Takes one choice after the other down the list, and then back up, until the value stays at the end.
function Controls:choose(element)
    local value = element.value
    for _, direction in ipairs({'dpadDown', 'dpadUp'}) do
        for _ = 1, Controls.mostChoices do
            self:press('south')
            Controls.rest()
            self:press(direction)
            self:press('south')
            Controls.rest()
            local now = Controls.find(element.id)
            if not now then
                return
            end
            if now.value == value then
                break
            end
            value = now.value
        end
    end
end

-- Uses each action of the map of the test once in each way, with the play area in focus, which reads them. Returns whether the test is still there.
function Controls:useActions()
    for _, name in ipairs(input.actionNames()) do
        if not Controls.ownActions[name] and not self.actionsUsed[name] then
            self.actionsUsed[name] = true
            self.actions = self.actions + 1
            self.current = string.format('the action "%s"', name)
            self:focusPlayArea()
            local definition = input.actionDefinition(name)
            for _, push in ipairs(Controls.pushes) do
                local bindings = definition and definition[push.list]
                if bindings and #bindings > 0 then
                    self:push(name, bindings, push)
                end
            end
            if self:hasLeft() then
                return false
            end
            if scene.top() ~= self.scene then
                scene.popTo(Controls.depth)
                Controls.rest(Controls.coverFrames)
            end
        end
    end
    return true
end

function Controls:focusPlayArea()
    self.playArea = false
    for _, element in ipairs(accessibility.elements()) do
        if element.role == 'playArea' then
            accessibility.perform(element.id, 'focus')
            Controls.rest(4)
            self.playArea = accessibility.focused() == element.id
            return
        end
    end
end

-- Pushes the first binding of the list that the gamepad has. A list of keys alone, and the button that goes back, reach the action through a source of it.
function Controls:push(name, bindings, push)
    for _, entry in ipairs(self.playArea and bindings or {}) do
        local binding = type(entry) == 'table' and entry.binding or entry
        local button = type(binding) == 'string' and binding:match('^button:(%a+)$')
        if button and button ~= 'east' and button ~= 'back' then
            self:press(button)
            Controls.rest()
            return
        end
        local axis, sign = tostring(binding):match('^axis:(%a+)([+-])$')
        if axis then
            self:lean({[axis] = sign == '+' and 1 or -1})
            return
        end
        local side = tostring(binding):match('^stick:(%a+)$')
        if side == 'left' or side == 'right' then
            for _, move in ipairs(Controls.stickMoves) do
                self:lean({[side .. 'X'] = move[1], [side .. 'Y'] = move[2]})
            end
            return
        end
    end

    local source = input.addActionSource(name, {'automaticRun'}, {owner = self})
    source:update(push.value, push.vector)
    Controls.rest(Controls.holdFrames)
    source:remove()
    Controls.rest()
end

function Controls:lean(axes)
    self.pad:write({axes = axes})
    Controls.rest()
    self.pad:write({})
    Controls.rest(Controls.holdFrames)
end

return Controls
