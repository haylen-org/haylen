-- One pointer over the play area of a test for every device: the mouse, the first finger on the screen and a cursor that the `cursor` action moves and the `press` action presses. A test that only points loads `Pointer.actions`, so the keys, both sticks, the directional pad and a remote move the cursor and the accept buttons press, while a test whose own actions take those loads `Pointer.aimActions`, which leaves the pointer the right stick and the right trigger. The option `pointer` of the frame of a test makes its pointer, loads the actions, updates it and draws it. With `confined = true` the pointer starts in the middle of the play area, or at the share of it that `origin` gives, such as `{0.5, 0.85}` near the middle of its bottom edge, and never leaves it, and with `shown = true` it draws its ring for every device instead of only for the cursor of the actions. The ring shows once the player moves the pointer or presses with it, so it never covers what a test shows where the pointer starts.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Pointer = haylen.class('Pointer')

Pointer.cursorSpeed = 1100
Pointer.actions = {
    {name = 'cursor', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'stick:right'}},
    {name = 'press', type = 'button', bindings = {'key:enter', 'key:space', 'button:south', 'axis:rightTrigger+'}},
}
Pointer.hint = 'The arrows or a stick aim, and Enter, the south button or the right trigger press.'
Pointer.aimActions = {
    {name = 'cursor', type = 'vector', bindings = {'stick:right'}},
    {name = 'press', type = 'button', bindings = {'axis:rightTrigger+'}},
}
Pointer.aimHint = 'A gamepad aims with the right stick and presses with the right trigger.'

function Pointer:init(options)
    options = options or {}
    self.confined = options.confined
    self.origin = options.origin or {0.5, 0.5}
    self.shown = options.shown
    self.x, self.y = input.mousePosition()
    self.worldX, self.worldY = 0, 0
    self.down, self.pressed, self.released = false, false, false
    self.moved = false
    self.steered = false
end

-- Follows the devices over the play area of `test`. Presses only start inside the play area, and a press keeps going wherever it moves.
function Pointer:update(dt, test)
    local stage = test.stage
    if not stage then
        return
    end
    local wasDown = self.down
    if self.confined and not self.started then
        self.started = true
        self:goToOrigin(stage)
    end
    self:follow()
    self:steer(dt, stage)
    if self.confined or self.steered then
        self.x, self.y = m.clamp(self.x, stage.x, stage:right()), m.clamp(self.y, stage.y, stage:bottom())
    end

    if self.source == nil then
        self:start(test.stage)
    elseif not self:held() then
        self.source, self.finger = nil, nil
    end

    self.down = self.source ~= nil
    self.pressed = self.down and not wasDown
    self.released = wasDown and not self.down
    self.worldX, self.worldY = test.camera:screenToWorld(self.x, self.y)
end

function Pointer:goToOrigin(stage)
    self.x, self.y = stage.x + stage.width * self.origin[1], stage.y + stage.height * self.origin[2]
end

-- Follows the finger that presses, or else the first finger on the screen, or else the mouse once it moves or presses.
function Pointer:follow()
    if self.finger ~= nil then
        local touch = input.findTouch(self.finger)
        if touch ~= nil then
            self.x, self.y = touch.x, touch.y
        end
        return
    end

    local first = input.touches()[1]
    if first ~= nil then
        self.x, self.y = first.x, first.y
        self.moved, self.steered = true, false
        return
    end

    local dx, dy = input.mouseDelta()
    if dx ~= 0 or dy ~= 0 or input.mousePressed('left') then
        self.x, self.y = input.mousePosition()
        self.moved, self.steered = true, false
    end
end

-- Moves the cursor with the actions while no finger and no button of the mouse holds the pointer. The mouse may rest anywhere on the screen, or nowhere on a device without one, so a cursor that the actions take over outside the play area starts at its origin.
function Pointer:steer(dt, stage)
    local x, y = input.vector('cursor')
    local holds = self.source ~= nil and self.source ~= 'action'
    if holds or (x == 0 and y == 0 and not input.pressed('press')) then
        return
    end
    if not self.steered and not stage:contains({self.x, self.y}) then
        self:goToOrigin(stage)
    end
    self.moved, self.steered = true, true
    self.x = self.x + x * Pointer.cursorSpeed * dt
    self.y = self.y + y * Pointer.cursorSpeed * dt
end

-- A finger lands where it touches, while the mouse hovers first, so the controls that either lands on keep the press. The cursor of the actions never leaves the play area, so it presses wherever the mouse rests.
function Pointer:start(area)
    local first = input.touches()[1]
    if first ~= nil and first.phase == 'began' then
        if area:contains({first.x, first.y}) and not ui.usingPointer(first.id) then
            self.source, self.finger = 'touch', first.id
        end
    elseif input.pressed('press') then
        self.source = 'action'
    elseif input.mousePressed('left') and area:contains({self.x, self.y}) and not ui.usingPointer() then
        self.source = 'mouse'
    end
end

function Pointer:held()
    if self.source == 'touch' then
        local touch = input.findTouch(self.finger)
        return touch ~= nil and touch.phase ~= 'ended' and touch.phase ~= 'cancelled'
    elseif self.source == 'mouse' then
        return input.mouseDown('left')
    end
    return input.down('press')
end

-- Shows the cursor of the actions, which has no system cursor of its own, or the pointer of every device when it is shown, once the player moved it.
function Pointer:draw()
    if self.moved and (self.shown or self.steered) then
        graphics2d.beginScreen()
        graphics2d.drawRing(self.x, self.y, 18, 4, self.down and '#FFFFD54F' or '#FFFFFFFF', {layer = 100})
        graphics2d.drawCircle(self.x, self.y, 4, '#FFFFFFFF', {layer = 100})
    end
end

return Pointer
