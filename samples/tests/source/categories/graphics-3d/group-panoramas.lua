-- Group cameras and panoramas: a courtyard of pillars of the colors of the palette on the plinth of the stage, seen through three panes of a group camera in its middle that prepares the courtyard once for all three, or captured in every direction from its middle into a cube, an equirectangular or a stereo panorama, which a board in the courtyard and a sprite both show while the camera of the stage turns around the courtyard.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local GroupPanoramas = haylen.class('GroupPanoramas', Stage3D)

GroupPanoramas.modes = {
    {id = 'group', text = 'Group camera'},
    {id = 'cube', text = 'Cube panorama'},
    {id = 'equirectangular', text = 'Equirectangular panorama'},
    {id = 'stereo', text = 'Stereo panorama'},
}

-- The colors of the palette that the pillars take around the courtyard, so every direction of a panorama shows a color of its own.
GroupPanoramas.colors = {'bad', 'accent', 'good', 'body', 'soft', 'wood', 'resting', 'scenery'}

-- The radius of the ring of pillars and of the ring of balls, the height of a pillar, and where the group camera and the panoramas stand, in meters.
GroupPanoramas.pillarRing = 4
GroupPanoramas.ballRing = 2.4
GroupPanoramas.pillarHeight = 2.6
GroupPanoramas.middle = m.vec3(0, 1.5, 1.3)

-- The board stands at the back of the courtyard, at most this wide and high in meters, its lower edge this high above the plinth.
GroupPanoramas.boardAt = -2.6
GroupPanoramas.boardWidth = 3.2
GroupPanoramas.boardHeight = 1.6
GroupPanoramas.boardFoot = 0.5

-- The turn between two panes of the group in radians, which their field of view across matches, and the share of the view that the sprite of the panorama takes.
GroupPanoramas.paneTurn = 0.7
GroupPanoramas.spriteShare = 0.32
GroupPanoramas.frameColor = '#FFF5EBD6'

-- The image that the board shows while the first panorama draws, in pixels, with its colors and the size of its text.
GroupPanoramas.waitSize = m.vec2(512, 256)
GroupPanoramas.waitColor = '#FF242A38'
GroupPanoramas.waitText = '#FFE8EAF2'
GroupPanoramas.waitTextSize = 34

GroupPanoramas.bounds = m.box3d({-4.4, 0, -4.4}, {4.4, 2.8, 4.4})
GroupPanoramas.yaw = math.rad(-20)
GroupPanoramas.pitch = math.rad(30)

GroupPanoramas.code = [[
graphics3d.renderGroup(world, group, {left, middle, right})
local photo = graphics3d.capturePanoramaAsync(world, camera, {layout = 'cube', size = 128}):await()
local texture = graphics.newTexture(photo.image, {filter = 'linear'})
boardMaterial.emissiveTexture = texture
graphics2d.draw(texture, x, y, {width = width, height = height})]]

function GroupPanoramas:enter()
    self.time = 0
    self.mode = 'group'
    self:look({bounds = GroupPanoramas.bounds, yaw = GroupPanoramas.yaw, pitch = GroupPanoramas.pitch})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local height = GroupPanoramas.pillarHeight
    local pillar = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.7, height, 0.7), radius = 0.05, segments = 3}))
    local ball = graphics3d.newMesh(primitives.sphere({radius = 0.35, widthSegments = 40, heightSegments = 20}))
    for index = 0, 7 do
        local angle = index / 8 * math.pi * 2
        local material = self:material(GroupPanoramas.colors[index + 1])
        local pillarRing, ballRing = GroupPanoramas.pillarRing, GroupPanoramas.ballRing
        world:add({mesh = pillar, materials = {material}, transform = m.compose({math.sin(angle) * pillarRing, height / 2, -math.cos(angle) * pillarRing})})
        world:add({mesh = ball, materials = {material}, transform = m.compose({math.sin(angle + 0.4) * ballRing, 0.35, -math.cos(angle + 0.4) * ballRing})})
    end
    self:buildBoard(world)

    -- The three panes share the place of the group camera, which sees everything they see through its wide field of view.
    local middle = GroupPanoramas.middle
    self.group = OrbitView.newEye({position = middle, fieldOfView = 2.6, fovAxis = 'horizontal'})
    self.groupPanes = {}
    for index = 1, 3 do
        self.groupPanes[index] = OrbitView.newEye({position = middle, fieldOfView = GroupPanoramas.paneTurn})
    end
    -- The panoramas clear to the backdrop and leave out the ambient occlusion of the screen, which a capture in every direction draws for each of its tiles.
    local backdrop = OrbitView.backdropStops[1][2]
    self.center = OrbitView.newEye({position = middle, clear = 'color', clearColor = backdrop, effects = {}})
    self.eyes = OrbitView.newEye({position = middle, clear = 'color', clearColor = backdrop, effects = {}, stereo = {eyeSeparation = 0.064}})
    self:frame({
        hint = 'The group camera prepares the courtyard once, with its frustum, its lights and its shadows, and each of its three panes draws that list from its own direction. A panorama draws every direction around the middle of the courtyard over the next frames, as the six faces of a cube, as an equirectangular image whose middle column looks at the board, or as a stereo image with an eye in each half, and the board and the sprite in the corner show it.',
        controls = {
            ui.formField{label = 'View', ui.stepper{id = 'mode', items = GroupPanoramas.modes, selected = self.mode, wrap = true, onChange = function(event) self.mode = event.value end}},
        },
    })
end

-- The board at the back of the courtyard: a dark screen in a wooden frame on two legs, which shows the last panorama as the light it gives off, as bright as the camera of the stage shows the colors of the panorama, and a sentence that says the panorama is drawing until the first one arrives.
function GroupPanoramas:buildBoard(world)
    self.waiting = graphics.newRenderTarget(GroupPanoramas.waitSize.x, GroupPanoramas.waitSize.y, {filter = 'linear'})
    self.waitingCamera = graphics2d.newCamera()
    self.waitingCamera.x = GroupPanoramas.waitSize.x / 2
    self.waitingCamera.y = GroupPanoramas.waitSize.y / 2
    self.boardMaterial = graphics3d.newMaterial({baseColor = {r = 0.04, g = 0.04, b = 0.05, a = 1}, roughness = 0.9, emissiveColor = {r = 1, g = 1, b = 1, a = 1}, emissiveTexture = self.waiting.texture, emissiveStrength = 1 / OrbitView.exposure})
    local front = m.vec3(0, 0, 1)
    local face = graphics3d.newMesh({
        positions = {m.vec3(-0.5, -0.5, 0), m.vec3(0.5, -0.5, 0), m.vec3(0.5, 0.5, 0), m.vec3(-0.5, 0.5, 0)},
        normals = {front, front, front, front},
        uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
        indices = {1, 2, 3, 1, 3, 4},
    })
    self.board = world:add({mesh = face, materials = {self.boardMaterial}})
    self.boardFrame = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 3})), materials = {self:material('wood')}})
    local leg = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.1, GroupPanoramas.boardFoot + GroupPanoramas.boardHeight, 0.1), radius = 0.02, segments = 3}))
    self.legs = {world:add({mesh = leg, materials = {self:material('wood')}}), world:add({mesh = leg, materials = {self:material('wood')}})}
    self:fitBoard(2)
end

-- The board keeps the proportions of the panorama it shows, as wide and high as the board allows, with its frame and its legs around it.
function GroupPanoramas:fitBoard(aspect)
    local height = math.min(GroupPanoramas.boardHeight, GroupPanoramas.boardWidth / aspect)
    local width = height * aspect
    local middle = m.vec3(0, GroupPanoramas.boardFoot + height / 2, GroupPanoramas.boardAt)
    self.board.transform = m.compose(middle, nil, {width, height, 1})
    self.boardFrame.transform = m.compose(middle - m.vec3(0, 0, 0.04), nil, {width + 0.16, height + 0.16, 0.06})
    local legHeight = GroupPanoramas.boardFoot + GroupPanoramas.boardHeight
    for index, leg in ipairs(self.legs) do
        local side = index == 1 and -1 or 1
        leg.transform = m.compose({side * (width / 2 + 0.13), legHeight / 2, GroupPanoramas.boardAt - 0.04})
    end
end

-- Captures the panorama of the kind, and once it arrives, puts it on the board and in the sprite.
function GroupPanoramas:capture(kind)
    self.captured = kind
    self.capturing = true
    local layout = kind == 'cube' and 'cube' or 'equirectangular'
    local camera = kind == 'stereo' and self.eyes or self.center
    local size = kind == 'cube' and 128 or 256
    haylen.spawn(function()
        local photo, failure = graphics3d.capturePanoramaAsync(self:renderWorld(), camera, {layout = layout, size = size, owner = self}):await()
        self.capturing = false
        if not photo then
            self.summary = 'the panorama failed: ' .. failure
            return
        end
        self.panorama = graphics.newTexture(photo.image, {filter = 'linear'})
        self.aspect = photo.image.width / photo.image.height
        self.shown = kind
        self.boardMaterial.emissiveTexture = self.panorama
        self:fitBoard(self.aspect)
        self.summary = string.format('Panorama of %d by %d pixels from %d tiles', photo.image.width, photo.image.height, photo.tiles)
    end, {owner = self})
end

-- The panes of the group turn together, the left one a turn of a pane to the left of the middle one and the right one a turn to its right.
function GroupPanoramas:turnPanes()
    local yaw = math.sin(self.time * 0.3) * 0.6
    self.group.rotation = m.fromAxisAngle(m.up(), yaw)
    for index, pane in ipairs(self.groupPanes) do
        pane.rotation = m.fromAxisAngle(m.up(), yaw + (2 - index) * GroupPanoramas.paneTurn)
    end
end

function GroupPanoramas:update(dt)
    GroupPanoramas.super.update(self, dt)
    self.time = self.time + dt
    self:turnPanes()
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

-- The group draws its panes side by side over the view from the middle of the courtyard, and a panorama shows on the board in the view of the stage and in a sprite in the lower left corner of the view.
function GroupPanoramas:drawViews()
    if not self.panorama then
        self:drawWaiting()
    end
    local stage = self.stage
    if self.mode ~= 'group' then
        self.orbit:render(stage)
        self:drawSprite()
        return
    end
    self.orbit:drawBackdrop(stage)
    if not stage then
        return
    end
    local view = self.orbit.panes[1].view or stage
    OrbitView.place(self.group, view)
    self.group.fovAxis = 'horizontal'
    local width = (view.width - OrbitView.gap * 2) / 3
    for index, pane in ipairs(self.groupPanes) do
        OrbitView.place(pane, m.rect2d(view.x + (index - 1) * (width + OrbitView.gap), view.y, width, view.height))
        pane.fovAxis = 'horizontal'
    end
    graphics3d.renderGroup(self:renderWorld(), self.group, self.groupPanes)
end

-- Draws the image of the board while the first panorama draws: the sentence that says so on the dark of the screen.
function GroupPanoramas:drawWaiting()
    local size = GroupPanoramas.waitSize
    graphics2d.beginTarget(self.waiting, self.waitingCamera, {clear = GroupPanoramas.waitColor})
    graphics2d.drawText(nil, 'Capturing the panorama', size.x / 2, size.y / 2, {size = GroupPanoramas.waitTextSize, color = GroupPanoramas.waitText, anchor = {0.5, 0.5}, wrap = false})
end

-- The panorama of the mode in a light frame in the lower left corner of the view.
function GroupPanoramas:drawSprite()
    local view = self.orbit.panes[1].view
    if not view or self.shown ~= self.mode then
        return
    end
    local width = math.min(view.width * GroupPanoramas.spriteShare, view.height * GroupPanoramas.spriteShare * self.aspect)
    local height = width / self.aspect
    local x, y = view.x + 12, view.y + view.height - height - 12
    graphics2d.beginScreen({order = 1})
    graphics2d.drawRect({x = x - 3, y = y - 3, width = width + 6, height = height + 6}, GroupPanoramas.frameColor)
    graphics2d.draw(self.panorama, x, y, {width = width, height = height, pivotX = 0, pivotY = 0})
end

return GroupPanoramas
