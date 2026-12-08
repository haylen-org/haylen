-- Labels that follow the world: name plates of the 2D renderer over the buildings of a village in 3D and over a cart that rolls around its square, each placed every frame where its point of the world lands on the screen. The person turns and moves the view and the plates follow, drags a signpost whose plate goes with it, lets the plates shrink with distance, hides the plates of points that a building stands in front of, and shows an arrow at the edge of the view toward each point that is out of sight.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local Village = require('categories.hybrid.village')
local shapes = require('categories.graphics-3d.shapes')

local WorldLabels = haylen.class('WorldLabels', Stage3D)

-- The size of the text of a plate, the distance at which a plate keeps that size, and the room of the arrows inside the edge of the view.
WorldLabels.textSize = 20
WorldLabels.distance = 9
WorldLabels.edge = 28

-- The cart rolls on a circle around the square, this far from its middle, in this many seconds a turn.
WorldLabels.cartRadius = 1.4
WorldLabels.cartTurn = 12

WorldLabels.code = [[
local x, y, depth = camera:project(m.vec3(0.00, 2.30, -4.50))
local scale = m.clamp(9 / depth, 0.6, 1.4)
local hidden = m.ray3dBetween(camera.position, point):cast(house) ~= nil
graphics2d.beginScreen({order = 1})
graphics2d.drawText(nil, 'Mill', x, y, {size = 20 * scale, anchor = {0.5, 1}})]]

function WorldLabels:enter()
    local world = self:renderWorld()
    self.village = Village({world = world})
    self.time = 0
    self.cart = world:add({mesh = shapes.box(0.5), materials = {graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.45, b = 0.2, a = 1}, roughness = 0.7})}})
    self.sign = {position = m.vec3(0, 0, 4.5)}
    self.post = world:add({mesh = shapes.box(1), materials = {graphics3d.newMaterial({baseColor = {r = 0.45, g = 0.3, b = 0.18, a = 1}, roughness = 0.9})}})

    -- Every plate names a point of the world, the top of a building, the cart or the signpost.
    self.labels = {}
    for _, building in ipairs(self.village.buildings) do
        self.labels[#self.labels + 1] = {text = building.name, point = building.top, building = building}
    end
    self.cartLabel = {text = 'Cart', point = m.vec3(0, 0, 0)}
    self.signLabel = {text = 'Signpost', point = m.vec3(0, 0, 0)}
    self.labels[#self.labels + 1] = self.cartLabel
    self.labels[#self.labels + 1] = self.signLabel
    self.focus = self.labels[5]
    self.options = {scale = true, hide = true, arrows = true}
    self:place(self.sign.position)
    self.orbit:frame(m.box({-4.5, 0, -5.5}, {4.5, 3.4, 5}))

    self:addHandle({id = 'sign', text = 'Signpost', box = m.box({-6, 0, -6}, {6, 0, 6}), color = Test.warm, get = function() return self.sign.position end, set = function(point) self:place(point) end})
    self:frame({
        hint = 'Each plate is drawn by the 2D renderer at the point of the screen where its point of the world lands, so it stays flat and sharp at any distance. A point behind the camera or past the edge of the view gets an arrow instead, and a building that stands in front of a point hides its plate.',
        controls = {
            ui.toggle{id = 'scale', text = 'Shrink with distance', checked = true, onChange = function(event) self:choose('scale', event.checked) end},
            ui.toggle{id = 'hide', text = 'Hide behind buildings', checked = true, onChange = function(event) self:choose('hide', event.checked) end},
            ui.toggle{id = 'arrows', text = 'Arrows toward points out of sight', checked = true, onChange = function(event) self:choose('arrows', event.checked) end},
        },
    })
end

function WorldLabels:choose(key, on)
    self.options[key] = on
end

-- The signpost stands where the person puts it, and its plate floats over it.
function WorldLabels:place(point)
    self.sign.position = point
    self.post.transform = m.compose(point + m.vec3(0, 0.6, 0), m.quat(), m.vec3(0.12, 1.2, 0.12))
    self.signLabel.point = point + m.vec3(0, 1.5, 0)
end

-- Where a plate shows: the point of the screen, the scale of its text, and whether it is in sight, behind a building or out of the view.
function WorldLabels:locate(label)
    local eye = self:eye()
    local x, y, depth = eye:project(label.point)
    local view = self.orbit.panes[1].view or self.stage
    label.x, label.y, label.depth = x, y, depth
    label.scale = self.options.scale and m.clamp(WorldLabels.distance / math.max(depth, 0.01), 0.6, 1.4) or 1
    if depth <= 0 or not view:contains({x, y}) then
        label.state = 'away'
        return
    end
    label.state = 'shown'
    if not self.options.hide then
        return
    end
    local ray = m.ray3dBetween(eye.position, label.point)
    for _, building in ipairs(self.village.buildings) do
        if building ~= label.building and ray:cast(building.box) then
            label.state = 'hidden'
            return
        end
    end
end

-- The card follows the plate of the point that the view looks at most directly.
function WorldLabels:showCode()
    local label = self.focus
    local point = label.point
    local lines = {
        string.format('local x, y, depth = camera:project(m.vec3(%.2f, %.2f, %.2f))', point.x, point.y, point.z),
        self.options.scale and string.format('local scale = m.clamp(9 / depth, 0.6, 1.4) -- %.2f', label.scale or 1) or 'local scale = 1',
    }
    if self.options.hide then
        lines[#lines + 1] = string.format('local hidden = m.ray3dBetween(camera.position, point):cast(house) ~= nil -- %s', tostring(label.state == 'hidden'))
    end
    lines[#lines + 1] = 'graphics2d.beginScreen({order = 1})'
    lines[#lines + 1] = string.format("graphics2d.drawText(nil, '%s', x, y, {size = 20 * scale, anchor = {0.5, 1}})", label.text)
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function WorldLabels:update(dt)
    WorldLabels.super.update(self, dt)
    if not self.stage then
        return
    end
    self.time = self.time + dt
    local angle = self.time / WorldLabels.cartTurn * math.pi * 2
    local at = m.vec3(math.cos(angle) * WorldLabels.cartRadius, 0.25, math.sin(angle) * WorldLabels.cartRadius)
    self.cart.transform = m.compose(at, m.fromAxisAngle(m.vec3(0, 1, 0), -angle), m.vec3(1.2, 0.8, 0.8))
    self.cartLabel.point = at + m.vec3(0, 0.75, 0)

    -- The card follows the plate nearest the middle of the view.
    local counts = {shown = 0, hidden = 0, away = 0}
    local forward, best = self:eye().forward, -2
    for _, label in ipairs(self.labels) do
        self:locate(label)
        counts[label.state] = counts[label.state] + 1
        local facing = (label.point - self:eye().position):normalized():dot(forward)
        if facing > best then
            best, self.focus = facing, label
        end
    end
    self:showCode()
    self:status(string.format('Plates shown %d, hidden behind buildings %d, out of sight %d', counts.shown, counts.hidden, counts.away))
end

function WorldLabels:render()
    self.village:sync()
    WorldLabels.super.render(self)
end

function WorldLabels:draw(area)
    for _, label in ipairs(self.labels) do
        if label.x then
            if label.state == 'shown' then
                self:drawPlate(label)
            elseif label.state == 'away' and self.options.arrows then
                self:drawArrow(label)
            end
        end
    end
end

-- A plate is a rounded box as wide as its text with a stem down to its point.
function WorldLabels:drawPlate(label)
    local size = WorldLabels.textSize * label.scale
    local width = graphics2d.measureText(nil, label.text, {size = size}) + size
    local height = size * 1.5
    local x, y = label.x, label.y - size * 0.6
    local color = label == self.focus and Test.warm or Test.accent
    graphics2d.drawLine(label.x, label.y, x, y, 2, color, {layer = 40})
    graphics2d.drawShape({x - width / 2, y - height, width, height}, {kind = 'rectangle', radius = height / 2, color = '#E0101420', borderWidth = 2, borderColor = color, layer = 41})
    graphics2d.drawText(nil, label.text, x, y - height / 2, {size = size, color = Test.ink, anchor = {0.5, 0.5}, layer = 42})
end

-- An arrow on the edge of the view points toward a point out of sight, from the middle of the view, and a point behind the camera points the other way, as a turn of the head would bring it in.
function WorldLabels:drawArrow(label)
    local view = self.orbit.panes[1].view or self.stage
    local cx, cy = view.x + view.width / 2, view.y + view.height / 2
    local dx, dy = label.x - cx, label.y - cy
    if label.depth <= 0 then
        dx, dy = -dx, -dy
    end
    local length = math.sqrt(dx * dx + dy * dy)
    if length < 1 then
        return
    end
    dx, dy = dx / length, dy / length
    local reachX = (view.width / 2 - WorldLabels.edge) / math.max(math.abs(dx), 1.0e-4)
    local reachY = (view.height / 2 - WorldLabels.edge) / math.max(math.abs(dy), 1.0e-4)
    local reach = math.min(reachX, reachY)
    local x, y = cx + dx * reach, cy + dy * reach
    local side = 10
    graphics2d.drawLine(x - dx * 18 - dy * side, y - dy * 18 + dx * side, x, y, 4, Test.accent, {layer = 41})
    graphics2d.drawLine(x - dx * 18 + dy * side, y - dy * 18 - dx * side, x, y, 4, Test.accent, {layer = 41})
    Test.caption(label.text, x - dx * 30, y - dy * 30, {size = 16, color = Test.ink, anchor = {0.5, 0.5}, wrap = false, layer = 41})
end

return WorldLabels
