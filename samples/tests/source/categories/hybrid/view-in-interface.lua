-- A 3D view inside an interface: a model of the test project drawn through a camera in perspective into a render target, which shows twice, as a picture of the 2D renderer on a card in the play area and as an image of the UI in the panel beside it. The person turns the model by dragging over the play area, with the arrows, WASD, the left stick or the remote, picks the model and the size of the render target, tilts the picture on the card and clears the target to a color or leaves it transparent, so the card shows through around the model.
local animation3d = require('haylen.animation3d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Test = require('harness.test')

local ViewInInterface = haylen.class('ViewInInterface', Test)

-- The models the person picks, each with the point the camera looks at and its distance from it.
ViewInInterface.models = {
    {id = 'cottage', text = 'Cottage', file = 'models-3d/cottage.glb', target = m.vec3(0, 0.9, 0), distance = 4.2},
    {id = 'windmill', text = 'Windmill', file = 'models-3d/windmill.glb', target = m.vec3(0, 1.6, 0), distance = 7.5},
    {id = 'crane', text = 'Crane', file = 'models-3d/crane.glb', target = m.vec3(1, 1.2, 0), distance = 5.5},
}
ViewInInterface.sizes = {{id = '128', text = '128 pixels'}, {id = '256', text = '256 pixels'}, {id = '512', text = '512 pixels'}}

-- How far the model turns for each point that the pointer travels and for each second of a full stick, and how far the camera looks down at it.
ViewInInterface.pointerTurn = 0.01
ViewInInterface.stickTurn = 2
ViewInInterface.pitch = math.rad(18)

-- The colors the render target clears to, which show around the model because the camera clears only the depth.
ViewInInterface.backdrop = '#FF2A3550'
ViewInInterface.clear = '#00000000'

ViewInInterface.actions = {
    {name = 'previewTurn', type = 'vector', left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, bindings = {'stick:left'}},
}

ViewInInterface.code = [[
local target = graphics.newRenderTarget(256, 256, {filter = 'linear'})
local camera = graphics3d.newCamera({clear = 'depth'})
graphics.beginCapture(target, {clear = '#FF2A3550'})
graphics3d.render(world, camera)
graphics.endCapture()
graphics2d.draw(target.texture, x, y, {rotation = 0.00, blend = 'premultiplied'})]]

function ViewInInterface:enter()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.world:addLight({type = 'hemisphere', color = {r = 0.62, g = 0.74, b = 1, a = 1}, groundColor = {r = 0.32, g = 0.27, b = 0.22, a = 1}, intensity = 0.9})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.86, a = 1}, intensity = 3, direction = m.vec3(-0.6, -2, -0.9), castsShadows = true})
    self.eye3d = graphics3d.newCamera({fieldOfView = math.rad(40), farPlane = 100, clear = 'depth'})
    self.picked = ViewInInterface.models[2]
    self.size = 256
    self.turn = math.rad(-30)
    self.tilt = 0
    self.transparent = false
    self.press = nil
    self:makeTarget()
    self:show(self.picked.id)

    self:frame({
        hint = 'The camera draws the model into a render target, and the texture of the target is a picture like any other: the 2D renderer draws it turned on the card, and the UI shows it as an image that "ui.setImage" names. The camera clears only the depth, so the clear of the capture shows around the model, and a transparent clear leaves only the model, so the card shows around it. Drag over the play area or use the arrows, WASD, the left stick or the remote to turn the model.',
        play = true,
        controls = {
            ui.image{id = 'preview', image = '@preview', width = 220, height = 220, radius = 16},
            ui.formField{label = 'Model', ui.stepper{id = 'model', items = ViewInInterface.items(), selected = self.picked.id, wrap = true, onChange = function(event) self:show(event.value) end}},
            ui.formField{label = 'Render target', ui.stepper{id = 'size', items = ViewInInterface.sizes, selected = tostring(self.size), wrap = true, onChange = function(event) self:resizeTarget(tonumber(event.value)) end}},
            ui.formField{label = 'Tilt of the picture', ui.slider{id = 'tilt', min = -30, max = 30, step = 1, value = 0, showValue = true, decimals = 0, onChange = function(event) self.tilt = math.rad(event.value) end}},
            ui.toggle{id = 'transparent', text = 'Transparent clear', checked = false, onChange = function(event) self.transparent = event.checked end},
        },
    })
    self:loadActions({actions = ViewInInterface.actions})
end

function ViewInInterface:exit()
    ui.removeImage('@preview')
    ViewInInterface.super.exit(self)
end

-- The items of the stepper of the models.
function ViewInInterface.items()
    local items = {}
    for _, model in ipairs(ViewInInterface.models) do
        items[#items + 1] = {id = model.id, text = model.text}
    end
    return items
end

-- Makes the render target of the size and gives it to the UI by its name, in place of the one before it.
function ViewInInterface:makeTarget()
    self.target = graphics.newRenderTarget(self.size, self.size, {filter = 'linear'})
    ui.setImage('@preview', self.target)
end

function ViewInInterface:resizeTarget(size)
    self.size = size
    self:makeTarget()
end

-- Shows the model of the id in place of the one before it, with the animations of its file playing.
function ViewInInterface:show(id)
    for _, model in ipairs(ViewInInterface.models) do
        if model.id == id then
            self.picked = model
        end
    end
    if self.model then
        self.model:remove()
    end
    local document = gltf.read(self.picked.file)
    self.model = Model(document, {world = self.world})
    for index, clip in ipairs(animation3d.clipsFromGltf(document)) do
        local node = self.model:node(document.animations[index].channels[1].node)
        local animator = animation3d.animator(node:addComponent('animator3d', {clip = clip.name}))
        animator:addClip(clip)
    end
end

-- A drag over the play area turns the model, as do the arrows, WASD, the left stick and the remote.
function ViewInInterface:follow(dt)
    local x, y = input.vector('previewTurn')
    self.turn = self.turn + x * ViewInInterface.stickTurn * dt

    local touches = input.touches()
    local px, py, down, usingUi
    if #touches == 1 then
        px, py, down, usingUi = touches[1].x, touches[1].y, true, ui.usingPointer(touches[1].id)
    else
        px, py = input.mousePosition()
        down, usingUi = input.mouseDown('left'), ui.usingPointer()
    end
    if down and not self.press and self.stage:contains({px, py}) and not usingUi then
        self.press = {x = px}
    elseif down and self.press then
        self.turn = self.turn + (px - self.press.x) * ViewInInterface.pointerTurn
        self.press.x = px
    elseif not down then
        self.press = nil
    end
end

-- The card follows the size of the target, its clear and the tilt of the picture.
function ViewInInterface:showCode()
    local text = table.concat({
        string.format("local target = graphics.newRenderTarget(%d, %d, {filter = 'linear'})", self.size, self.size),
        "local camera = graphics3d.newCamera({clear = 'depth'})",
        string.format("graphics.beginCapture(target, {clear = '%s'})", self.transparent and ViewInInterface.clear or ViewInInterface.backdrop),
        'graphics3d.render(world, camera)',
        'graphics.endCapture()',
        string.format("graphics2d.draw(target.texture, x, y, {rotation = %.2f, blend = 'premultiplied'})", self.tilt),
    }, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function ViewInInterface:update(dt)
    ViewInInterface.super.update(self, dt)
    if not self.stage then
        return
    end
    self:follow(dt)
    local picked = self.picked
    local back = m.vec3(math.sin(self.turn) * math.cos(ViewInInterface.pitch), math.sin(ViewInInterface.pitch), math.cos(self.turn) * math.cos(ViewInInterface.pitch))
    self.eye3d.position = picked.target + back * picked.distance
    self.eye3d:lookAt(picked.target)
    self:showCode()
    self:status(string.format('%s in a render target of %d by %d pixels, turned %.0f degrees, %d triangles', picked.text, self.size, self.size, math.deg(self.turn) % 360, self.model:triangles()))
end

-- The camera draws into the render target first, and then the card draws the texture of the target as a picture.
function ViewInInterface:render()
    self.model:sync()
    graphics.beginCapture(self.target, {clear = self.transparent and ViewInInterface.clear or ViewInInterface.backdrop})
    graphics3d.render(self.world, self.eye3d)
    graphics.endCapture()
    ViewInInterface.super.render(self)
end

-- The card holds the picture, the name of the model and the size of the target, in the middle of the play area.
function ViewInInterface:draw(area)
    local side = math.min(area.width * 0.7, area.height * 0.78 - 60)
    local width, height = side + 48, side + 112
    local left, top = (area.width - width) / 2, (area.height - height) / 2
    graphics2d.drawShape({left, top, width, height}, {kind = 'rectangle', radius = 20, color = '#FF3A2F5C', borderWidth = 3, borderColor = Test.warm, layer = 1})
    graphics2d.drawShape({left + 16, top + 16, width - 32, side + 16}, {kind = 'rectangle', radius = 14, color = '#FF5B4A8A', layer = 2})
    graphics2d.draw(self.target.texture, area.width / 2, top + 24 + side / 2, {width = side, height = side, rotation = self.tilt, blend = 'premultiplied', layer = 3})
    Test.caption(self.picked.text, area.width / 2, top + side + 44, {size = 26, color = Test.ink, anchor = {0.5, 0}, wrap = false, layer = 4})
    Test.caption(string.format('A render target of %d by %d pixels', self.size, self.size), area.width / 2, top + side + 78, {size = 17, color = Test.muted, anchor = {0.5, 0}, wrap = false, layer = 4})
end

return ViewInInterface
