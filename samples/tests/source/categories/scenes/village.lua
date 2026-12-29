-- The scene of 3D that its test pushes: a windmill and a cottage in the world that the scene owns, whose models load in `load` with progress, whose sails turn only while the scene is on top and whose nodes, lights and render world end with the scene as it unloads.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

local OrbitView = require('harness.orbit-view')
local navigation = require('harness.navigation')

local Village = haylen.class('Village')

-- The places of the buildings, whose models stand on a base 10 centimeters thick.
Village.millAt = m.vec3(-1.6, 0.1, 0)
Village.cottageAt = m.vec3(2.6, 0, 0.6)
Village.prefab = nodes.newPrefab({
    dimension = 3,
    name = 'village',
    children = {
        {prefab = 'models-3d/windmill.glb', name = 'mill', position = {Village.millAt.x, Village.millAt.y, Village.millAt.z}},
        {prefab = 'models-3d/cottage.glb', name = 'cottage', position = {Village.cottageAt.x, Village.cottageAt.y, Village.cottageAt.z}},
    },
})

-- How long the scene turns its sails before the overlay covers it, how long the overlay stays and how long the sails turn after it, in seconds, and how fast they turn in radians per second.
Village.before = 1.6
Village.covered = 1.4
Village.after = 1.2
Village.speed = 1.4

assets.defineGroups({groups = {village = {'models-3d/windmill.glb', 'models-3d/cottage.glb'}}})

-- The overlay that covers the village and lets it keep rendering.
local Cover = haylen.class('Cover')

-- The `test` leaves with the scenes that cover it.
function Cover:init(test)
    self.test = test
    self.transparent = true
end

function Cover:enter()
    timer.after(Village.covered, function() scene.pop() end, {owner = self})
end

function Cover:update()
    navigation.followLeave(self.test)
end

function Cover:render()
    graphics2d.beginScreen()
    local area = graphics2d.canvasBounds()
    graphics2d.drawRect(area, '#66000000')
    graphics2d.drawText(nil, 'Another scene covers the village, so its sails stop', area.x + area.width / 2, area.y + area.height * 0.12, {size = 34, anchor = {0.5, 0.5}, maxWidth = area.width - 96, align = 'center', layer = 1})
end

-- The `test` holds the stage whose camera, plinth and light the scene shares, and hears each hook of the scene.
function Village:init(test)
    self.test = test
    self.turned = 0
    self.wasCovered = false
end

function Village:load(context)
    self.test:heard('load')
    context:progress(0, 'Reading the models')
    context:preloadAsync('village'):await()

    context:progress(0.5, 'Placing the buildings')
    self.place = scene.world(self)
    local view, _, sun = OrbitView.lightWorld(self.place, self.test.yaw)
    self.view, self.sun = view, sun
    self.test:ground({world = self.view})
    self.root = self.place:instantiateAsync(Village.prefab, {owner = self}):await()
    self.sails = self.root:find('mill/Windmill/Tower/Cap/Sails')
    self.camera = OrbitView.newEye()
    context:progress(1, 'Ready')
end

function Village:enter()
    self.test:heard('enter')
end

-- The village hears this hook as it shows and again as the overlay left it, and then it leaves too.
function Village:enterTransitionFinished()
    if self.wasCovered then
        timer.after(Village.after, function() scene.pop(self.test:transition()) end, {owner = self})
        return
    end

    self.wasCovered = true
    timer.after(Village.before, function() scene.push(Cover(self.test), {effect = 'crossFade', duration = 0.3}) end, {owner = self})
end

function Village:covered()
    self.test:heard('covered')
end

function Village:uncovered()
    self.test:heard('uncovered')
end

function Village:exit()
    self.test:heard('exit')
end

function Village:unload()
    self.test:heard('unload')
    assets.unloadGroup('village')
end

function Village:update(dt)
    navigation.followLeave(self.test)
    self.turned = self.turned + dt * Village.speed
    self.sails.rotation = m.fromAxisAngle(m.vec3(0, 0, 1), self.turned)
end

-- The village shows through a twin of the camera of the stage, so the buildings stand on the plots that the test shows.
function Village:render()
    local eye, sun = self.test:eye(), self.test.orbit.panes[1].sun
    self.sun.shadowCascades, self.sun.shadowDistance = sun.shadowCascades, sun.shadowDistance
    self.camera.position, self.camera.rotation = eye.position, eye.rotation
    self.camera.viewport, self.camera.fovAxis = eye.viewport, eye.fovAxis
    graphics3d.render(self.view, self.camera)
end

return Village
