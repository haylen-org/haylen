-- The showroom: the render world of the chair on a round floor in the light of a room painted as a panorama of high dynamic range, the camera that the person turns around the chair and the notes that point at its parts, which follow the choices that the person picks.
local assets = require('haylen.assets')
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Chair = require('chair')
local Product = require('product')

local Showroom = haylen.class('Showroom')

-- The box around the chair in meters, which the camera frames, and the box that a pan keeps the point the camera turns around in.
Showroom.bounds = m.box3d({-0.45, 0, -0.48}, {0.45, 0.84, 0.42})
Showroom.reach = m.box3d({-0.7, 0, -0.7}, {0.7, 0.9, 0.7})
Showroom.center = m.vec3(0, 0.4, 0)
Showroom.start = m.vec3(0.55, 0.45, 1)

-- The light of the showroom: the room around the chair, whose tall window, softbox and strip light the metals of the chair mirror, and a soft key from the side of the window that grounds the chair with its shadow. The panorama gives a surface that faces up the light of a white sky of the radiance 1, so its intensity is the illuminance of the room over pi. The exposure and the neutral curve show the fabrics in the colors of their samples, and the backdrop is light that the exposure brings back to the paper of the app.
Showroom.exposure = 0.35
Showroom.roomIntensity = 3.2 / math.pi
Showroom.keyIntensity = 4.7
Showroom.keyDirection = m.vec3(0.45, -0.8, -0.4)
Showroom.backdrop = {{0, '#FFEFEBE4'}, {1, '#FFE4DDD2'}}
Showroom.floorColor = '#FFE4DDD2'
Showroom.fieldOfView = math.rad(32)

-- The sides that the buttons of the views look at the chair from.
Showroom.views = {front = m.vec3(0, 0.35, 1), side = m.vec3(1, 0.35, 0.15), above = m.vec3(0.3, 2.2, 0.6)}

-- The input of a frame in which the keys and the sticks belong to the controls of the options, so the camera only eases on.
Showroom.still = {}

-- The notes that point at the parts, each at a point of the chair with its card up and away from it.
Showroom.notes = {
    {part = 'fabric', at = m.vec3(0.18, 0.78, -0.36), offset = m.vec3(0.32, 0.22, 0)},
    {part = 'arms', at = m.vec3(-0.36, 0.6, 0.2), offset = m.vec3(-0.34, 0.2, 0.1)},
    {part = 'finish', at = m.vec3(0.33, 0.06, 0.3), offset = m.vec3(0.36, 0.12, 0.2)},
}

-- Builds the render world in the world of the scene `owner`, the camera, and the notes as GUIs that end with `owner`.
function Showroom:init(owner)
    local world = scene.world(owner)
    self.world = graphics3d.renderWorld(world)
    self.notesShown = true
    self.away = false
    self:light()
    self:addFloor()
    self.chair = Chair(world)
    self:addCamera()
    self:addNotes(owner)
    self:apply()

    events.on('configurationChanged', function()
        self:apply()
    end, {owner = owner})
end

function Showroom:light()
    local room = assets.texture('environments/showroom.hdr', {filter = 'linear'})
    self.world.environment = lighting3d.newEnvironment({sky = 'panorama', texture = room, intensity = Showroom.roomIntensity})
    self.world:addLight({type = 'directional', color = m.color('#FFFFF6EA'), intensity = Showroom.keyIntensity, direction = Showroom.keyDirection, castsShadows = true, shadowMapSize = 2048, shadowCascades = 2, shadowDistance = 8, sourceAngle = 0.03})
end

function Showroom:addFloor()
    local disc = graphics3d.primitives.ring({innerRadius = 0, outerRadius = 3, thetaSegments = 96})
    local floor = graphics3d.newMaterial({baseColor = m.color(Showroom.floorColor), roughness = 0.95})
    self.world:add({mesh = graphics3d.newMesh(disc), materials = {floor}, castsShadows = false})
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
    self.chair:apply()
    self:showNotes()
end

function Showroom:showNotes()
    for _, view in ipairs(self.noteViews) do
        local visible = self.notesShown and not self.away and not (view.part == 'arms' and Product.selection.arms == 'none')
        -- The whole GUI hides, since the line down to the chair belongs to its anchor and not to the card.
        view.gui.visible = visible
        view.gui:set('value', {text = Product.chosen(view.part).name})
    end
end

function Showroom:setNotesShown(shown)
    self.notesShown = shown
    self:showNotes()
end

-- Hides the notes while the room of the person shows the chair in place of the showroom.
function Showroom:setAway(away)
    self.away = away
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
