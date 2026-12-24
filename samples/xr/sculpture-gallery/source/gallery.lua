-- The gallery: the render world of the hall with the four pieces, their labels and the floor that a person walks on, which every way of visiting shares.
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local log = require('haylen.log')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local Collection = require('collection')
local Hall = require('hall')
local Label = require('label')
local Sculpture = require('sculpture')
local Teleport = require('teleport')

local Gallery = haylen.class('Gallery')

-- The exposure and the tone mapping that show the colors of the hall as its palette names them under its sun and its bounce.
Gallery.exposure = 0.35
Gallery.toneMapping = 'neutral'

-- Where the middle of a board beside a piece lies: to its side, over the floor and along z, in meters.
Gallery.boardSide = 1.02
Gallery.boardHeight = 1.32
Gallery.boardZ = -1.35

-- The part of the floor of the room of the person that shows the shadow of a piece, in meters, and how dark it is.
Gallery.shadowSize = 4
Gallery.shadowStrength = 0.55

-- Builds the gallery in the world of the scene `owner`, whose load then waits for `Gallery:prepare`.
function Gallery:init(owner)
    self.world = graphics3d.renderWorld(scene.world(owner))
    self.hall = Hall(self.world)
    self.sculptures = {}
    self.labels = {}
    for index, piece in ipairs(Collection.pieces) do
        self.sculptures[index] = Sculpture(self.world, piece)
        self.labels[index] = Label(self.world, piece, owner)
        self.labels[index]:stand(Gallery.boardAt(piece, 1), Gallery.standing(piece))
    end
    self:addShadowFloor()

    events.on('pieceChanged', function(changed)
        for index, piece in ipairs(Collection.pieces) do
            if piece.id == changed.id then
                self.sculptures[index]:refresh()
                self.labels[index]:refresh()
            end
        end
    end, {owner = owner})
end

-- Bakes the floor that a person walks on, whose voxels are fine enough for the plinths, and the reflections of the hall, inside a task that waits for both.
function Gallery:prepare(owner)
    self.floor = assert(navigation3d.buildNavMeshAsync(Gallery.groundPlan(), {agentRadius = 0.3, agentHeight = 1.8, agentMaxClimb = 0.1, cellSize = 0.1, cellHeight = 0.05, regionMinArea = 1, owner = owner}):await())
    self.teleport = Teleport(self.world, self.floor)
    self:reflectHall(owner)
end

-- The place on the floor where a person looks at the piece from, the ring of the hall.
function Gallery.standing(piece)
    return m.vec3(piece.x, 0, Hall.ring.z)
end

-- The middle of the board to the right of the piece, or to its left for a `side` of -1.
function Gallery.boardAt(piece, side)
    return m.vec3(piece.x + side * Gallery.boardSide, Gallery.boardHeight, Gallery.boardZ)
end

-- The floor of the hall with what stands on it: the plinths and the posts of the boards on both sides of every piece.
function Gallery.groundPlan()
    local plan = navigation3d.newSourceGeometry()
    local size, plinth = Hall.size, Sculpture.plinth
    plan:addBox(m.obb3d(m.vec3(0, -0.05, 0), nil, m.vec3(size.x / 2, 0.05, size.z / 2)))
    for _, piece in ipairs(Collection.pieces) do
        plan:addBox(m.obb3d(m.vec3(piece.x, plinth.y / 2, Sculpture.z), nil, plinth / 2))
        for _, side in ipairs({-1, 1}) do
            local at = Gallery.boardAt(piece, side)
            plan:addCylinder({at.x, 0, at.z}, {at.x, at.y, at.z}, 0.05)
        end
    end
    return plan
end

-- The metals of the pieces mirror the hall itself, which one capture from its middle turns into their sky. The bounce of the hall gives the ambient light, so the sky gives none.
function Gallery:reflectHall(owner)
    local probe = graphics3d.newCamera({position = m.vec3(0, 1.4, 0), layers = Hall.layer, nearPlane = 0.05, farPlane = 40})
    local sky = lighting3d.newEnvironment({ambient = 'color', ambientIntensity = 0})
    local reflections, message = graphics3d.captureSkyAsync(self.world, probe, sky, {resolution = 256, owner = owner}):await()
    if not reflections then
        log.warning('The metals of the gallery mirror nothing. ' .. message)
        return
    end
    self.world.environment = reflections
end

-- An invisible floor that shows nothing but the shadow of a piece, for the room of the person.
function Gallery:addShadowFloor()
    local size = Gallery.shadowSize
    local shadow = graphics3d.newMaterial({model = 'shadowOnly', alphaMode = 'blend', baseColor = m.color(0, 0, 0, Gallery.shadowStrength)})
    self.shadowFloor = self.world:add({mesh = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(size, size)})), materials = {shadow}, visible = false})
end

-- Shows the piece alone on the floor of the room of the person, or the whole hall for nil.
function Gallery:showAlone(alone)
    self.hall:setShown(alone == nil)
    for index, piece in ipairs(Collection.pieces) do
        local shown = alone == nil or piece == alone
        self.sculptures[index]:setShown(shown)
        self.labels[index]:setShown(shown)
    end
    self.shadowFloor.visible = alone ~= nil
    if alone then
        self.shadowFloor.transform = m.compose({alone.x, 0, Sculpture.z})
    end
end

-- The piece that a place on the floor lies nearest to.
function Gallery:nearest(place)
    local best, distance
    for _, piece in ipairs(Collection.pieces) do
        local far = math.abs(piece.x - place.x)
        if not distance or far < distance then
            best, distance = piece, far
        end
    end
    return best
end

-- The piece whose sculpture holds the instance, or nil.
function Gallery:pieceOf(instance)
    for index, sculpture in ipairs(self.sculptures) do
        if sculpture:owns(instance) then
            return Collection.pieces[index]
        end
    end
    return nil
end

-- The distance along the ray to the nearest label, or nil.
function Gallery:labelDistance(ray)
    local nearest
    for _, label in ipairs(self.labels) do
        local distance = label:distance(ray)
        if distance and (not nearest or distance < nearest) then
            nearest = distance
        end
    end
    return nearest
end

-- The corners of the way over the floor from one place to another, around the plinths, or the straight line for a place that the floor does not reach.
function Gallery:route(from, to)
    local path = self.floor:findPath(from, to)
    if path.status ~= 'complete' then
        return {from, to}
    end
    local corners = {from}
    for index = 2, #path.points - 1 do
        corners[index] = m.vec3(path.points[index].x, 0, path.points[index].z)
    end
    corners[#corners + 1] = to
    return corners
end

-- Walks over the floor from one place toward another, sliding along the walls and around the plinths, and returns where the walk ends. A person who stepped off the floor in their own room walks from there freely.
function Gallery:walk(from, to)
    local stop = self.floor:moveAlongSurface(from, to)
    if not stop then
        return to
    end
    return m.vec3(stop.position.x, 0, stop.position.z)
end

function Gallery:update(dt)
    for _, sculpture in ipairs(self.sculptures) do
        sculpture:update(dt)
    end
end

return Gallery
