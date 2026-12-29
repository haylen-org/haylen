-- A stage of 3D that compares one world through two cameras with a line that the person drags across the view: the camera `before` draws the part on the left of the line, backdrop included, over what the camera of the pane drew, so a setting of the camera, such as an effect of the screen or a curve of tone mapping, shows on one side and not on the other, or two settings show side by side. The mouse and a finger drag the line, and the slider `Split` moves it from the keyboard, a gamepad or a remote. A plate on each side of the line names what that side shows.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local text = require('haylen.text')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local WipeStage = haylen.class('WipeStage', Stage3D)

-- The distance in points within which a press takes the line, the width of the line, the radius of its knob, and the plates that name the sides, in the units of the screen.
WipeStage.lineReach = 28
WipeStage.lineWidth = 3
WipeStage.knobRadius = 14
WipeStage.plateHeight = 28
WipeStage.platePadding = 10
WipeStage.plateText = 16
WipeStage.plateMargin = 10
WipeStage.plateColor = '#C0101420'

function WipeStage:init(entry)
    WipeStage.super.init(self, entry)
    self.before = OrbitView.newEye({effects = {}})
    self.split = 0.5
    self.labels = {'Without', 'With'}
    self.splitting = false
end

-- Mounts the frame with the slider `Split` first among the controls of the test and the way to move the line in the hint.
function WipeStage:frame(options)
    local controls = {ui.formField{label = 'Split', ui.slider{id = 'split', min = 0, max = 1, value = self.split, onChange = function(event) self.split = event.value end}}}
    for _, control in ipairs(options.controls or {}) do
        controls[#controls + 1] = control
    end
    options.controls = controls
    options.hint = options.hint .. ' Drag the line across the view or move the Split slider to show more of either side.'
    WipeStage.super.frame(self, options)
end

-- Names what the left and the right of the line show.
function WipeStage:setLabels(left, right)
    self.labels[1], self.labels[2] = left, right
end

-- Where the line crosses the view on the screen.
function WipeStage:lineX(view)
    return view.x + view.width * self.split
end

-- A press near the line takes it and moves it until the press ends, since a press on a handle never reaches the test.
function WipeStage:press(ray, pane, phase, x, y)
    local view = self.orbit.panes[1].view
    if not view then
        return false
    end
    if phase == 'began' then
        self.splitting = view:contains({x, y}) and math.abs(x - self:lineX(view)) <= WipeStage.lineReach
        return self.splitting
    end
    if phase == 'moved' then
        self.split = math.min(math.max((x - view.x) / view.width, 0), 1)
        self:set('split', {value = self.split})
        return true
    end
    self.splitting = false
    return true
end

-- Draws the world through the camera of the pane, then the part on the left of the line again through the camera `before`, which follows the camera of the pane and clears to the backdrop of the stage in the light of the pane, so no effect of the pane, such as one of the display or the output, shows on the left, and the line with its plates over both.
function WipeStage:render()
    WipeStage.super.render(self)
    local pane = self.orbit.panes[1]
    local view = pane.view
    if not view then
        return
    end

    local eye, before = pane.eye, self.before
    if self.split > 0.001 then
        before.position = eye.position
        before.rotation = eye.rotation
        before.fieldOfView = eye.fieldOfView
        before.fovAxis = eye.fovAxis
        before.projection = eye.projection
        before.edges = eye.edges
        local viewport = eye.viewport
        before.viewport = viewport
        if self.daylight ~= pane.daylight then
            self.daylight = pane.daylight
            before.background = OrbitView.background(pane.daylight)
        end
        before.scissor = {x = viewport.x, y = viewport.y, width = viewport.width * self.split, height = viewport.height}
        graphics3d.render(pane.world, before)
    end

    graphics2d.beginScreen({order = 2})
    graphics2d.pushClip(self.stage)
    local x = self:lineX(view)
    local active = self.splitting
    graphics2d.drawLine(x, view.y, x, view.y + view.height, WipeStage.lineWidth, '#E6FFFFFF', {layer = 1})
    local middle = view.y + view.height / 2
    graphics2d.drawCircle(x, middle, WipeStage.knobRadius, active and '#F0101420' or '#C0101420', {layer = 2})
    graphics2d.drawRing(x, middle, WipeStage.knobRadius, active and 5 or 3, '#FFFFFFFF', {layer = 3})
    self:plate(self.labels[1], x - WipeStage.plateMargin, view.y + WipeStage.plateMargin, 1)
    self:plate(self.labels[2], x + WipeStage.plateMargin, view.y + WipeStage.plateMargin, 0)
end

-- Draws a line of text on a plate as wide as the text, whose top corner at the side `anchor`, 1 for the right and 0 for the left, lies at the point.
function WipeStage:plate(content, x, y, anchor)
    local size = WipeStage.plateText
    local textWidth = text.measure(nil, content, {size = size})
    local width = textWidth + WipeStage.platePadding * 2
    local left = x - width * anchor
    graphics2d.drawRect({left, y, width, WipeStage.plateHeight}, WipeStage.plateColor, {layer = 4})
    graphics2d.drawText(nil, content, left + width / 2, y + WipeStage.plateHeight / 2, {size = size, color = '#FFFFFFFF', anchor = {0.5, 0.5}, wrap = false, layer = 5})
end

return WipeStage
