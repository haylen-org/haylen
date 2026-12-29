-- The starter 3D app of Haylen: a block that turns on a round stand under a sky, with the name of the app over it. A drag, a stick or two fingers turn the camera, and the wheel or a pinch brings it closer.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')

local Home = {}
Home.__index = Home

function Home.new()
    return setmetatable({angle = 0.6}, Home)
end

function Home:load()
    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere', intensity = 0.6})
    self.view:addLight({type = 'directional', color = '#FFF1DC', intensity = 5, direction = m.vec3(-0.5, -0.8, -0.6), castsShadows = true})

    -- One unit is one meter, y points up, and a mesh lies around its middle.
    local primitives = graphics3d.primitives
    local ground = graphics3d.newMesh(primitives.cylinder({topRadius = 40, bottomRadius = 40, height = 0.2, radialSegments = 96}))
    self.view:add({mesh = ground, materials = {graphics3d.newMaterial({baseColor = '#7FA65A', roughness = 0.95})}, transform = m.compose({0, -0.5, 0})})
    local stand = graphics3d.newMesh(primitives.cylinder({topRadius = 1.7, bottomRadius = 1.9, height = 0.4, radialSegments = 64}))
    self.view:add({mesh = stand, materials = {graphics3d.newMaterial({baseColor = '#D9C3A0', roughness = 0.8})}, transform = m.compose({0, -0.2, 0})})
    local block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.3, 1.3, 1.3), radius = 0.14, segments = 6}))
    self.block = self.view:add({mesh = block, materials = {graphics3d.newMaterial({baseColor = '#F2703D', roughness = 0.35})}})

    self.camera = graphics3d.newCamera({position = m.vec3(0, 2.4, 6), target = m.vec3(0, 0.6, 0), clear = 'environment'})
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = m.vec3(0, 0.6, 0), minDistance = 3, maxDistance = 14, maxPitch = -0.05})
end

function Home:update(dt)
    self.angle = self.angle + dt * 0.6
    self.block.transform = m.compose({0, 0.65, 0}, m.fromAxisAngle(m.up(), self.angle))
    self.orbit:update(dt)
end

function Home:render()
    graphics3d.render(self.view, self.camera)

    -- The canvases of 2D draw over the view, such as the score and the menus of a game.
    local safe = viewport.safeRect()
    graphics2d.beginScreen({order = 1})
    graphics2d.drawText(nil, haylen.config.name, safe.x + safe.width / 2, safe.y + 48, {size = 72, anchor = {0.5, 0}})
end

scene.push(Home.new())
