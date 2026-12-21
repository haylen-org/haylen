-- The showroom: the render world of the chair on a round floor under the soft light of a studio, the camera that the person turns around the chair and the notes that point at its parts. Every choice of a part has a material of its own, so a new fabric or finish is a swap of the materials of the parts it covers, and the arms hide when the person picks the chair without them.
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Product = require('product')

local Showroom = haylen.class('Showroom')

-- The box around the chair in meters, which the camera frames, and the box that a pan keeps the point the camera turns around in.
Showroom.bounds = m.box3d({-0.45, 0, -0.48}, {0.45, 0.84, 0.42})
Showroom.reach = m.box3d({-0.7, 0, -0.7}, {0.7, 0.9, 0.7})
Showroom.center = m.vec3(0, 0.4, 0)
Showroom.start = m.vec3(0.55, 0.45, 1)

-- The light of the studio: a neutral sky over a warm bounce of the floor and a soft key from the front left that grounds the chair with its shadow. The exposure and the neutral curve show the fabrics in the colors of their samples, and the backdrop is light that the exposure brings back to the paper of the app.
Showroom.exposure = 0.35
Showroom.skyIntensity = 3.2
Showroom.keyIntensity = 4.7
Showroom.keyDirection = m.vec3(0.45, -0.8, -0.4)
Showroom.backdrop = {{0, '#FFEFEBE4'}, {1, '#FFE4DDD2'}}
Showroom.floorColor = '#FFE4DDD2'
Showroom.fieldOfView = math.rad(32)

-- The sides that the buttons of the views look at the chair from.
Showroom.views = {front = m.vec3(0, 0.35, 1), side = m.vec3(1, 0.35, 0.15), above = m.vec3(0.3, 2.2, 0.6)}

-- The input of a frame in which the keys and the sticks belong to the controls of the options, so the camera only eases on.
Showroom.still = {}

-- The four legs, under the corners of the seat.
Showroom.legCorners = {{-0.33, 0.3}, {0.33, 0.3}, {-0.33, -0.3}, {0.33, -0.3}}

-- The notes that point at the parts, each at a point of the chair with its card up and away from it.
Showroom.notes = {
    {part = 'fabric', at = m.vec3(0.18, 0.78, -0.36), offset = m.vec3(0.32, 0.22, 0)},
    {part = 'arms', at = m.vec3(-0.36, 0.6, 0.2), offset = m.vec3(-0.34, 0.2, 0.1)},
    {part = 'finish', at = m.vec3(0.33, 0.06, 0.3), offset = m.vec3(0.36, 0.12, 0.2)},
}

-- Builds the render world in the world of the scene `owner`, the camera, and the notes as GUIs that end with `owner`.
function Showroom:init(owner)
    self.world = graphics3d.renderWorld(scene.world(owner))
    self.fabrics = Showroom.materials(Product.part('fabric'))
    self.finishes = Showroom.materials(Product.part('finish'))
    self.notesShown = true
    self:light()
    self:addFloor()
    self:addChair()
    self:addCamera()
    self:addNotes(owner)
    self:apply()

    events.on('configurationChanged', function()
        self:apply()
    end, {owner = owner})
end

-- One material for each choice of a part, by the id of the choice.
function Showroom.materials(part)
    local materials = {}
    for _, choice in ipairs(part.choices) do
        materials[choice.id] = graphics3d.newMaterial({baseColor = m.color(choice.color), roughness = choice.roughness, metallic = choice.metallic or 0})
    end
    return materials
end

function Showroom:light()
    self.world:addLight({type = 'hemisphere', color = m.color('#FFF4F1EC'), groundColor = m.color('#FFD8CDBE'), intensity = Showroom.skyIntensity})
    self.world:addLight({type = 'directional', color = m.color('#FFFFF6EA'), intensity = Showroom.keyIntensity, direction = Showroom.keyDirection, castsShadows = true, shadowCascades = 1, shadowDistance = 8, sourceAngle = 0.03})
end

function Showroom:addFloor()
    local disc = graphics3d.primitives.ring({innerRadius = 0, outerRadius = 3, thetaSegments = 96})
    local floor = graphics3d.newMaterial({baseColor = m.color(Showroom.floorColor), roughness = 0.95})
    self.world:add({mesh = graphics3d.newMesh(disc), materials = {floor}, castsShadows = false})
end

-- The chair from rounded boxes and tapered legs, in meters: a seat base on four legs, a seat cushion, a back that leans away with its cushion, and two arms.
function Showroom:addChair()
    local primitives = graphics3d.primitives
    local base = primitives.roundedBox({size = m.vec3(0.82, 0.16, 0.78), radius = 0.05, segments = 6})
    local seat = primitives.roundedBox({size = m.vec3(0.6, 0.12, 0.62), radius = 0.055, segments = 6})
    local back = primitives.roundedBox({size = m.vec3(0.82, 0.48, 0.14), radius = 0.06, segments = 6})
    local cushion = primitives.roundedBox({size = m.vec3(0.58, 0.36, 0.13), radius = 0.055, segments = 6})
    self.upholstery = {
        self:place(graphics3d.newMesh(base), m.vec3(0, 0.28, 0)),
        self:place(graphics3d.newMesh(seat), m.vec3(0, 0.41, 0.06)),
        self:place(graphics3d.newMesh(back), m.vec3(0, 0.56, -0.33), Showroom.lean(0.12)),
        self:place(graphics3d.newMesh(cushion), m.vec3(0, 0.62, -0.22), Showroom.lean(0.2)),
    }

    local arm = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.11, 0.26, 0.74), radius = 0.045, segments = 6}))
    self.arms = {self:place(arm, m.vec3(-0.355, 0.47, 0)), self:place(arm, m.vec3(0.355, 0.47, 0))}

    local leg = graphics3d.newMesh(primitives.cylinder({topRadius = 0.024, bottomRadius = 0.014, height = 0.2, radialSegments = 24}))
    self.legs = {}
    for _, corner in ipairs(Showroom.legCorners) do
        self.legs[#self.legs + 1] = self:place(leg, m.vec3(corner[1], 0.1, corner[2]))
    end
end

-- The turn of a part that leans back by the angle in radians, its top away from the front of the chair.
function Showroom.lean(angle)
    return m.fromAxisAngle(m.vec3(1, 0, 0), -angle)
end

-- Adds a part of the chair at its place, with the fabric that `apply` replaces by the one the person picked.
function Showroom:place(mesh, position, rotation)
    local transform = rotation and m.compose(position, rotation) or m.compose(position)
    return self.world:add({mesh = mesh, materials = {self.fabrics[Product.defaults.fabric]}, transform = transform})
end

-- A camera in perspective that looks at the chair from the front right, which an orbit control turns around the chair from above the floor.
function Showroom:addCamera()
    local sweep = graphics.newImage(4, 256)
    sweep:fillGradient({angle = math.pi / 2, stops = Showroom.backdrop})
    local background = {image = graphics.newTexture(sweep, {filter = 'linear'}), fit = 'stretch', intensity = 1 / Showroom.exposure}
    local position = Showroom.center + Showroom.start:normalized() * 2.6
    self.camera = graphics3d.newCamera({position = position, fieldOfView = Showroom.fieldOfView, nearPlane = 0.05, farPlane = 50, clear = 'image', background = background, exposure = Showroom.exposure, post = {toneMapping = 'neutral'}, effects = {'ambientOcclusion'}})
    self.camera:lookAt(Showroom.center)
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = Showroom.center, targetBounds = Showroom.reach, minDistance = 0.9, maxDistance = 6, minPitch = -1.3, maxPitch = -0.05})
end

-- A card for each note, under the GUIs of the app, which an anchor holds by its point of the chair with a line down to it and fades while the chair covers that point.
function Showroom:addNotes(owner)
    self.noteViews = {}
    for _, note in ipairs(Showroom.notes) do
        local part = Product.part(note.part)
        local gui = ui.mount(ui.card{id = 'note', padding = {8, 14},
            ui.column{gap = 0,
                ui.label{text = part.title, font = 'caption', color = 'textMuted', wrap = false},
                ui.label{id = 'value', text = '', font = 'button', wrap = false},
            },
        }, {owner = owner, layer = -1})
        local anchor = graphics3d.newAnchor(self.camera, note.at, {offset = note.offset, leader = true, occlusion = 'fade'})
        gui:anchorTo(anchor)
        self.noteViews[#self.noteViews + 1] = {part = note.part, gui = gui, anchor = anchor}
    end
end

-- Gives the chair the materials of the choices that the person picked and the notes their names.
function Showroom:apply()
    local fabric = self.fabrics[Product.selection.fabric]
    local finish = self.finishes[Product.selection.finish]
    local arms = Product.selection.arms
    for _, instance in ipairs(self.upholstery) do
        instance.materials = {fabric}
    end
    for _, instance in ipairs(self.legs) do
        instance.materials = {finish}
    end
    for _, instance in ipairs(self.arms) do
        instance.visible = arms ~= 'none'
        instance.materials = {arms == 'matching' and finish or fabric}
    end
    self:showNotes()
end

function Showroom:showNotes()
    for _, view in ipairs(self.noteViews) do
        local visible = self.notesShown and not (view.part == 'arms' and Product.selection.arms == 'none')
        view.gui:set('note', {visible = visible})
        view.gui:set('value', {text = Product.chosen(view.part).name})
    end
end

function Showroom:setNotesShown(shown)
    self.notesShown = shown
    self:showNotes()
end

-- Frames the chair in the part of the view that the bars of the app leave free, the `area` as a share of the view of the `aspect`, through a lens shift that keeps the chair in the middle of that part while the camera turns around it.
function Showroom:frame(area, aspect)
    local pixels = area.width * aspect / area.height
    self.camera.fovAxis = pixels >= 1 and 'vertical' or 'horizontal'
    local framed = graphics3d.framing(self.camera, Showroom.bounds, aspect, {area = area, padding = 0.08})
    self.camera.projection = 'frustum'
    self.camera.edges = framed.edges
    self.orbit.target = framed.target
    self.orbit.distance = framed.distance
end

-- Turns the camera from the devices while the stage holds them, and only eases it on while the controls of the options hold the keys and the sticks.
function Showroom:update(dt, steering)
    if steering then
        self.orbit:update(dt)
        return
    end
    self.orbit:update(dt, Showroom.still)
end

function Showroom:lookFrom(view)
    self.orbit:lookFrom(Showroom.views[view])
end

function Showroom:render()
    graphics3d.render(self.world, self.camera)
end

return Showroom
