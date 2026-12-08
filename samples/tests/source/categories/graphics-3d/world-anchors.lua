-- World anchors: names that float over three walkers circling a wall, which shrink with distance and hide or fade while the wall covers them, and an objective marker that keeps to the edge of the view with an arrow while the slowly turning camera looks away from it.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local WorldAnchors = haylen.class('WorldAnchors', Test)

local kModes = {{id = 'fade', text = 'Fade'}, {id = 'hide', text = 'Hide'}, {id = 'none', text = 'Always show'}}

local kWalkers = {
    {name = 'Ada', color = {r = 0.85, g = 0.35, b = 0.3, a = 1}, radius = 3.2, speed = 0.45, phase = 0},
    {name = 'Bo', color = {r = 0.3, g = 0.6, b = 0.85, a = 1}, radius = 4.4, speed = -0.3, phase = 2.1},
    {name = 'Cy', color = {r = 0.4, g = 0.75, b = 0.35, a = 1}, radius = 5.6, speed = 0.22, phase = 4.2},
}

local kObjective = m.vec3(-9, 1, 6)

local kCode = [[
local anchor = graphics3d.newAnchor(camera, walker, {offset = m.vec3(0, 1.3, 0), occlusion = 'fade', scaleDistance = 8})
local tag = ui.mount(ui.panel{padding = 8, ui.label{text = 'Ada'}}, {owner = self})
tag:anchorTo(anchor)
local goal = graphics3d.newAnchor(camera, m.vec3(-9, 1, 6), {clampToScreen = true})
ui.mount(ui.panel{padding = 8, ui.label{text = 'Objective'}}, {owner = self}):anchorTo(goal)]]

function WorldAnchors:enter()
    self.time = 0
    self.mode = 'fade'
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.34, g = 0.36, b = 0.3, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.58, b = 0.52, a = 1}, roughness = 0.8})
    local gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.3, a = 1}, metallic = 1, roughness = 0.35})
    self.world:add({mesh = shapes.floor(30), materials = {ground}})
    local box = shapes.box(1)
    self.world:add({mesh = box, materials = {stone}, transform = m.compose({0, 1.25, 0}, nil, {5, 2.5, 0.5})})
    self.world:add({mesh = box, materials = {gold}, transform = m.compose(kObjective - m.vec3(0, 0.5, 0), nil, {0.8, 1, 0.8})})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.65, b = 0.8, a = 1}, groundColor = {r = 0.25, g = 0.22, b = 0.18, a = 1}, intensity = 0.7})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.92, b = 0.8, a = 1}, intensity = 2.5, direction = m.vec3(-0.4, -1, -0.3)})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 4, 10), clearColor = {r = 0.5, g = 0.65, b = 0.85, a = 1}})
    self:look()

    local body = shapes.box(1)
    self.walkers = {}
    for _, walker in ipairs(kWalkers) do
        local material = graphics3d.newMaterial({baseColor = walker.color, roughness = 0.6})
        local instance = self.world:add({mesh = body, materials = {material}, transform = self:place(walker)})
        local anchor = graphics3d.newAnchor(self.eye, instance, {offset = m.vec3(0, 1.3, 0), occlusion = 'fade', scaleDistance = 8, minScale = 0.5})
        local tag = ui.mount(ui.panel{padding = 8, ui.label{text = walker.name}}, {owner = self})
        tag:anchorTo(anchor)
        table.insert(self.walkers, {walker = walker, instance = instance, anchor = anchor})
    end

    self.goal = graphics3d.newAnchor(self.eye, kObjective + m.vec3(0, 0.8, 0), {clampToScreen = true})
    self.goalGui = ui.mount(ui.panel{padding = 8, ui.label{text = 'Objective'}}, {owner = self})
    self.goalGui:anchorTo(self.goal)

    self:frame({
        hint = 'The names follow the walkers and shrink as they walk away, fade or hide while the wall covers them, and the objective marker keeps to the edge of the view with an arrow toward it while the camera looks away.',
        code = kCode,
        controls = {
            ui.formField{label = 'Behind the wall', ui.stepper{id = 'mode', items = kModes, selected = 'fade', onChange = function(event) self:choose(event.value) end}},
        },
        focus = 'mode',
    })
end

function WorldAnchors:choose(mode)
    self.mode = mode
    for _, entry in ipairs(self.walkers) do
        entry.anchor.occlusion = mode
    end
end

-- The walker stands on the floor at its place on its circle around the wall.
function WorldAnchors:place(walker)
    local angle = walker.phase + self.time * walker.speed
    return m.compose({math.cos(angle) * walker.radius, 0.6, math.sin(angle) * walker.radius}, nil, {0.6, 1.2, 0.6})
end

-- The camera swings from side to side, so the objective leaves the view and comes back.
function WorldAnchors:look()
    local swing = math.sin(self.time * 0.2) * 0.9
    self.eye:lookAt(m.vec3(math.sin(swing) * 10, 0.5, 10 - math.cos(swing) * 10))
end

function WorldAnchors:update(dt)
    WorldAnchors.super.update(self, dt)
    self.time = self.time + dt
    for _, entry in ipairs(self.walkers) do
        entry.instance.transform = self:place(entry.walker)
    end
    self:look()
    self:count()
end

-- The view measures how much of a walker it sees only while its name fades or hides, and a walker outside the view is out of sight.
function WorldAnchors:count()
    if self.mode == 'none' then
        self:status('Names always show, so the view measures none of them')
        return
    end

    local seen = 0
    for _, entry in ipairs(self.walkers) do
        if entry.anchor.visibility >= 0.5 then
            seen = seen + 1
        end
    end
    self:status(string.format('Walkers in sight %d of %d', seen, #self.walkers))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area, which the anchors take too.
function WorldAnchors:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return WorldAnchors
