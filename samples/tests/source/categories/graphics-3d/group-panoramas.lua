-- Group cameras and panoramas: a courtyard of colored pillars seen through three panes of a group camera that prepares the courtyard once for all three, or captured in every direction into a cube, an equirectangular or a stereo panorama, which a board in the courtyard and a sprite both show.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local GroupPanoramas = haylen.class('GroupPanoramas', Test)

local kModes = {
    {id = 'group', text = 'Group camera'},
    {id = 'cube', text = 'Cube panorama'},
    {id = 'equirectangular', text = 'Equirectangular panorama'},
    {id = 'stereo', text = 'Stereo panorama'},
}

local kCode = [[
graphics3d.renderGroup(world, group, {left, middle, right})
local photo = graphics3d.capturePanorama(world, camera, {layout = 'cube', size = 128}):await()
local texture = graphics.newTexture(photo.image, {filter = 'linear'})
boardMaterial.baseColorTexture = texture
graphics2d.draw(texture, x, y, {width = width, height = height})]]

local kSky = {r = 0.55, g = 0.68, b = 0.9, a = 1}

function GroupPanoramas:enter()
    self.time = 0
    self.mode = 'group'
    self.world = graphics3d.newRenderWorld()
    local box = shapes.box(1)
    self.world:add({mesh = shapes.floor(24), materials = {graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})}})
    -- Pillars of their own colors all around, so every direction of a panorama shows a color of its own.
    for index = 0, 7 do
        local angle = index / 8 * math.pi * 2
        local hue = index / 8
        local paint = graphics3d.newMaterial({baseColor = {r = 0.55 + 0.4 * math.cos(hue * math.pi * 2), g = 0.55 + 0.4 * math.cos((hue - 1 / 3) * math.pi * 2), b = 0.55 + 0.4 * math.cos((hue - 2 / 3) * math.pi * 2), a = 1}, roughness = 0.6})
        self.world:add({mesh = box, materials = {paint}, transform = m.compose({math.sin(angle) * 6, 1.5, -math.cos(angle) * 6}, nil, {0.8, 3, 0.8})})
        self.world:add({mesh = shapes.sphere(0.4), materials = {paint}, transform = m.compose({math.sin(angle + 0.4) * 3.5, 0.4, -math.cos(angle + 0.4) * 3.5})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.3, b = 0.22, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1.2), castsShadows = true})

    -- The board shows the last panorama through an unlit material whose texture the test sets.
    self.boardMaterial = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.2, g = 0.2, b = 0.22, a = 1}})
    local front = m.vec3(0, 0, 1)
    local board = graphics3d.newMesh({
        positions = {m.vec3(-0.5, -0.5, 0), m.vec3(0.5, -0.5, 0), m.vec3(0.5, 0.5, 0), m.vec3(-0.5, 0.5, 0)},
        normals = {front, front, front, front},
        uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
        indices = {1, 2, 3, 1, 3, 4},
    })
    self.board = self.world:add({mesh = board, materials = {self.boardMaterial}})
    self:fitBoard(2)

    -- The three panes share the position of the group camera, which sees everything they see through its wide field of view.
    self.group = graphics3d.newCamera({position = m.vec3(0, 1.6, 1.5), fieldOfView = 2.6, fovAxis = 'horizontal', clearColor = kSky})
    self.panes = {}
    for index = 1, 3 do
        self.panes[index] = graphics3d.newCamera({position = self.group.position, clearColor = kSky})
    end
    self.center = graphics3d.newCamera({position = m.vec3(0, 1.6, 1.5), clearColor = kSky})
    self.eyes = graphics3d.newCamera({position = m.vec3(0, 1.6, 1.5), clearColor = kSky, stereo = {eyeSeparation = 0.064}})
    self.eye = graphics3d.newCamera({clearColor = kSky})
    self:frame({
        hint = 'The group camera prepares the courtyard once, with its frustum, its lights and its shadows, and each of its three panes draws that list from its own direction. A panorama draws every direction around the middle of the courtyard over the next frames, as the six faces of a cube, as an equirectangular image whose middle column looks at the board, or as a stereo image with an eye in each half, and the board and a sprite in the corner show it.',
        code = kCode,
        controls = {
            ui.formField{label = 'View', ui.stepper{id = 'mode', items = kModes, selected = self.mode, onChange = function(event) self.mode = event.value end}},
        },
        focus = 'mode',
    })
end

-- The board keeps the proportions of the panorama it shows, at most 4.8 meters wide and 2.4 meters high.
function GroupPanoramas:fitBoard(aspect)
    local height = math.min(2.4, 4.8 / aspect)
    local width = height * aspect
    self.board.transform = m.compose({0, 0.4 + height / 2, -2.5}, nil, {width, height, 1})
end

-- Captures the panorama of the kind, and once it arrives, puts it on the board and in the sprite.
function GroupPanoramas:capture(kind)
    self.captured = kind
    self.capturing = true
    local layout = kind == 'cube' and 'cube' or 'equirectangular'
    local camera = kind == 'stereo' and self.eyes or self.center
    local size = kind == 'cube' and 128 or 256
    self:spawn(function()
        local photo, failure = graphics3d.capturePanorama(self.world, camera, {layout = layout, size = size, owner = self}):await()
        self.capturing = false
        if not photo then
            self.summary = 'the panorama failed: ' .. failure
            return
        end
        self.panorama = graphics.newTexture(photo.image, {filter = 'linear'})
        self.aspect = photo.image.width / photo.image.height
        self.shown = kind
        self.boardMaterial.baseColor = {r = 1, g = 1, b = 1, a = 1}
        self.boardMaterial.baseColorTexture = self.panorama
        self:fitBoard(self.aspect)
        self.summary = string.format('Panorama of %d by %d pixels from %d tiles', photo.image.width, photo.image.height, photo.tiles)
    end)
end

-- The panes of the group turn together, the left one 0.7 radians to the left of the middle one and the right one 0.7 radians to its right.
function GroupPanoramas:turnPanes()
    local yaw = math.sin(self.time * 0.3) * 0.6
    self.group.rotation = m.fromAxisAngle(m.up(), yaw)
    for index, pane in ipairs(self.panes) do
        pane.rotation = m.fromAxisAngle(m.up(), yaw + (2 - index) * 0.7)
    end
end

function GroupPanoramas:update(dt)
    GroupPanoramas.super.update(self, dt)
    self.time = self.time + dt
    self:turnPanes()
    local sway = math.sin(self.time * 0.4)
    self.eye.position = m.vec3(sway * 2.5, 2.2, 6)
    self.eye:lookAt(m.vec3(0, 1.4, -2.5))
    -- The group shows the last panorama on its board, the equirectangular one from the start, and each panorama mode captures its own.
    local wanted = self.mode ~= 'group' and self.mode or self.captured or 'equirectangular'
    if wanted ~= self.captured and not self.capturing then
        self:capture(wanted)
    end
    local rendering = debugging.stats().rendering
    local line = string.format('Views %d, draw calls %d', rendering.views3D or 0, rendering.drawCalls or 0)
    if self.capturing then
        line = line .. ', capturing the panorama'
    elseif self.summary then
        line = line .. ', ' .. self.summary
    end
    self:status(line)
end

-- The group draws its panes side by side over the play area, and the panoramas show on the board in the view of the courtyard and in a sprite in the lower left corner of the play area.
function GroupPanoramas:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    local area = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}

    if self.mode == 'group' then
        self.group.viewport = area
        for index, pane in ipairs(self.panes) do
            pane.viewport = {x = area.x + area.width * (index - 1) / 3, y = area.y, width = area.width / 3, height = area.height}
        end
        graphics3d.renderGroup(self.world, self.group, self.panes)
        return
    end

    self.eye.viewport = area
    graphics3d.render(self.world, self.eye)
    if self.shown ~= self.mode then
        return
    end
    local width = math.min(stage.width * 0.45, stage.height * 0.45 * self.aspect)
    local height = width / self.aspect
    graphics2d.beginScreen({order = 1})
    graphics2d.drawRect({x = stage.x + 9, y = stage.y + stage.height - height - 15, width = width + 6, height = height + 6}, '#FFF5EBD6')
    graphics2d.draw(self.panorama, stage.x + 12, stage.y + stage.height - height - 12, {width = width, height = height, pivotX = 0, pivotY = 0})
end

return GroupPanoramas
