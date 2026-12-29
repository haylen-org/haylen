-- Resizable panel: a wooden nine-slice window that the mouse, a finger or the gamepad cursor moves by its middle and resizes by its edges and corners, while its text wraps inside the borders. The arrows, WASD, the directional pad and the left stick resize it too.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Pointer = require('harness.pointer')
local Test = require('harness.test')

local Resizable = haylen.class('Resizable', Test)

Resizable.border = 50
Resizable.grabReach = 22
-- The painted frame stops this many pixels inside its image along its edges and at its rounded corners, so the handles sit on the wood.
Resizable.edgeInset = 3
Resizable.cornerInset = 7
Resizable.fills = {{id = 'stretch', text = 'Stretch'}, {id = 'tile', text = 'Tile'}}
Resizable.text = 'Drag the middle to move the panel and the edges or corners to resize it. The corners keep their size, the edges and the center follow, and this text wraps inside the borders.'
Resizable.actions = {actions = {
    {name = 'resize', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left'}},
    Pointer.aimActions[1],
    Pointer.aimActions[2],
}}
Resizable.code = [[
local frame = graphics2d.newNineSlice(texture, {borders = {50, 50, 50, 50}})
graphics2d.drawNineSlice(frame, panel, '#FFFFFFFF', {borderScale = scale})  -- The rectangle the pointer edits.
graphics2d.pushClip(inner)
graphics2d.drawText(nil, text, inner.x, inner.y, {maxWidth = inner.width})
graphics2d.popClip()]]

function Resizable:init(entry)
    Resizable.super.init(self, entry)
    self.pointer = Pointer()
    self.scale = 1
end

function Resizable:enter()
    local border = Resizable.border
    self.slice = graphics2d.newNineSlice(assets.texture('nine-slice/parchment.png', {filter = 'linear'}), {borders = {border, border, border, border}})
    self:loadActions(Resizable.actions)
    self:frame{
        code = Resizable.code,
        hint = 'Drag with the mouse or a finger on the play area, or with the right stick and the right trigger. The arrows, WASD, the directional pad and the left stick resize the panel.',
        play = true,
        controls = {
            ui.formField{label = 'Fill', ui.segmentedControl{id = 'fill', items = Resizable.fills, selected = 'stretch', onChange = function(event) self.slice.fill = event.selected end}},
            ui.formField{label = 'Border scale', ui.slider{id = 'scale', min = 0.5, max = 2, value = 1, step = 0.1, showValue = true, onChange = function(event) self.scale = event.value end}},
            ui.button{id = 'reset', text = 'Reset', onClick = function() self:center() end},
        },
    }
end

-- Puts the panel back in the middle of the play area at its first size.
function Resizable:center()
    local width, height = math.min(620, self.area.width - 80), math.min(380, self.area.height - 80)
    self.panel = {x = (self.area.width - width) / 2, y = (self.area.height - height) / 2, width = width, height = height}
end

function Resizable:resize(area)
    if not self.panel then
        self:center()
    end
end

function Resizable:minimum()
    return Resizable.border * 2 * self.scale + 20
end

-- Finds what the point grabs: which edges it resizes, or the whole panel when it is inside.
function Resizable:grab(x, y)
    local panel, reach = self.panel, Resizable.grabReach
    local right, bottom = panel.x + panel.width, panel.y + panel.height
    if x < panel.x - reach or x > right + reach or y < panel.y - reach or y > bottom + reach then
        return nil
    end
    local grab = {left = math.abs(x - panel.x) < reach, right = math.abs(x - right) < reach, top = math.abs(y - panel.y) < reach, bottom = math.abs(y - bottom) < reach}
    grab.move = not (grab.left or grab.right or grab.top or grab.bottom)
    return grab
end

-- Moves or resizes the panel from the rectangle it had when the drag started, keeping it above its smallest size.
function Resizable:drag(x, y)
    local drag, minimum = self.dragging, self:minimum()
    local start = drag.start
    local dx, dy = x - drag.x, y - drag.y
    local left, top, right, bottom = start.x, start.y, start.x + start.width, start.y + start.height
    if drag.grab.move then
        left, top, right, bottom = left + dx, top + dy, right + dx, bottom + dy
    end
    if drag.grab.left then
        left = math.min(left + dx, right - minimum)
    end
    if drag.grab.right then
        right = math.max(right + dx, left + minimum)
    end
    if drag.grab.top then
        top = math.min(top + dy, bottom - minimum)
    end
    if drag.grab.bottom then
        bottom = math.max(bottom + dy, top + minimum)
    end
    self.panel = {x = left, y = top, width = right - left, height = bottom - top}
end

function Resizable:update(dt)
    Resizable.super.update(self, dt)
    if not self.panel then
        return
    end
    local pointer = self.pointer
    pointer:update(dt, self)
    local x, y = pointer.worldX, pointer.worldY
    if pointer.pressed then
        local grab = self:grab(x, y)
        if grab then
            self.dragging = {grab = grab, x = x, y = y, start = self.panel}
        end
    end
    if self.dragging and pointer.down then
        self:drag(x, y)
    elseif not pointer.down then
        self.dragging = nil
    end
    self.hover = self.dragging and self.dragging.grab or self:grab(x, y)

    local growX, growY = input.vector('resize')
    local minimum = self:minimum()
    self.panel.width = math.max(minimum, self.panel.width + growX * 400 * dt)
    self.panel.height = math.max(minimum, self.panel.height + growY * 400 * dt)
    self:status(self:story())
end

-- Tells what the pointer does to the panel, or its size while nothing holds it.
function Resizable:story()
    local grab = self.dragging and self.dragging.grab
    if not grab then
        return string.format('The panel is %.0f units wide and %.0f tall, and its text wraps inside its borders.', self.panel.width, self.panel.height)
    end
    if grab.move then
        return 'The pointer moves the panel by its middle.'
    end
    local vertical = grab.top and 'top' or grab.bottom and 'bottom'
    local horizontal = grab.left and 'left' or grab.right and 'right'
    if vertical and horizontal then
        return string.format('The pointer resizes the panel by its %s-%s corner, which keeps its size.', vertical, horizontal)
    end
    return string.format('The pointer resizes the panel by its %s edge, which stretches along.', vertical or horizontal)
end

function Resizable:draw(area)
    local panel = self.panel
    graphics2d.drawNineSlice(self.slice, panel, '#FFFFFFFF', {borderScale = self.scale})

    local inset = Resizable.border * self.scale
    local inner = {x = panel.x + inset, y = panel.y + inset, width = panel.width - inset * 2, height = panel.height - inset * 2}
    if inner.width > 0 and inner.height > 0 then
        graphics2d.pushClip(inner)
        graphics2d.drawText(nil, Resizable.text, inner.x + 6, inner.y + 4, {size = 26, color = '#FF3A2A1E', maxWidth = inner.width - 12, layer = 1})
        graphics2d.popClip()
    end

    -- Handles on the corners and the middle of every edge, lit while the pointer holds or points at them.
    local hover = self.hover
    local edge, corner = Resizable.edgeInset * self.scale, Resizable.cornerInset * self.scale
    local left, top, right, bottom = panel.x, panel.y, panel.x + panel.width, panel.y + panel.height
    local handles = {
        {left + corner, top + corner, 'left', 'top'}, {right - corner, top + corner, 'right', 'top'},
        {left + corner, bottom - corner, 'left', 'bottom'}, {right - corner, bottom - corner, 'right', 'bottom'},
        {left + panel.width / 2, top + edge, 'top'}, {left + panel.width / 2, bottom - edge, 'bottom'},
        {left + edge, top + panel.height / 2, 'left'}, {right - edge, top + panel.height / 2, 'right'},
    }
    for _, handle in ipairs(handles) do
        local lit = hover and hover[handle[3]] and (handle[4] == nil or hover[handle[4]])
        local radius = lit and 13 or 10
        graphics2d.drawShape({handle[1] - radius, handle[2] - radius + 3, radius * 2, radius * 2}, {kind = 'ellipse', color = '#66000000', softness = 4, layer = 2})
        graphics2d.drawShape({handle[1] - radius, handle[2] - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = lit and Test.warm or '#FFF2F3FF', borderWidth = 3, borderColor = '#FF15172A', layer = 3})
    end
end

function Resizable:ui()
    self.pointer:draw()
end

return Resizable
