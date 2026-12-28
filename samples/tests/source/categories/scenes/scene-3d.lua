-- A scene of 3D: the plinth of the test shows the empty plots of a windmill and a cottage. The test pushes the scene of the village, which loads both models in `load` behind a loading view with its progress and stands them on the plots. The sails turn while the village is on top, stop under a scene that covers it and turn on after, and the pop unloads the village with its world, which the line of the test tells with every hook in its order.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local LoadingView = require('categories.scenes.loading-view')
local Village = require('categories.scenes.village')
local Stage3D = require('harness.stage3d')
local navigation = require('harness.navigation')

local Scene3D = haylen.class('Scene3D', Stage3D)

Scene3D.bounds = m.box3d({-4.2, 0, -2.6}, {4, 3.7, 2.6})
Scene3D.yaw = math.rad(-25)
Scene3D.pitch = math.rad(20)

-- The seconds before the test opens the village by itself again.
Scene3D.stay = 2

Scene3D.effects = {{id = 'crossFade', text = 'Cross fade'}, {id = 'depthBlend', text = 'Depth blend'}, {id = 'fade', text = 'Fade'}}

Scene3D.code = [[
function Village:load(context)
    context:progress(0, 'Reading the models')
    context:preloadAsync('village'):await()
    context:progress(0.5, 'Placing the buildings')
    self.view = graphics3d.renderWorld(scene.world(self))
    self.root = scene.world(self):instantiateAsync(village, {owner = self}):await()
end
scene.push(Village(), {effect = 'crossFade', duration = 0.8, loading = LoadingView('Village'), loadingDelay = 0})]]

function Scene3D:enter()
    self.depth = scene.size()
    self:look({bounds = Scene3D.bounds, yaw = Scene3D.yaw, pitch = Scene3D.pitch})
    self:ground()
    self:plot('The plot of the windmill', Village.millAt, 5.2)
    self:plot('The plot of the cottage', Village.cottageAt, 2.7)

    self.hooks = {}
    self.effect = Scene3D.effects[1].id
    self.auto = true
    self.waited = 0
    self:frame({
        hint = 'Open pushes the scene of the village, which loads its models behind the loading view and stands them on the plots. Its sails stop while another scene covers it, and its pop takes its world away with every node and light.',
        actions = {navigation.leaveAction},
        controls = {
            ui.formField{label = 'Transition', ui.stepper{id = 'effect', items = Scene3D.effects, selected = self.effect, wrap = true, onChange = function(event) self.effect = event.value end}},
            ui.toggle{id = 'auto', text = 'Open by itself', checked = true, onChange = function(event) self.auto = event.checked end},
            ui.button{id = 'open', text = 'Open', onClick = function() self:open() end},
        },
    })
end

-- A thin slab where a building of the village stands, with its name.
function Scene3D:plot(text, at, side)
    local slab = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(side, 0.06, side), radius = 0.03}))
    self:renderWorld():add({mesh = slab, materials = {self:material('stone')}, transform = m.compose({at.x, 0.03, at.z})})
    self:label({text = text, at = m.vec3(at.x, 0.06, at.z), around = m.box3d({at.x - side / 4, 0, at.z - side / 4}, {at.x + side / 4, 0.06, at.z + side / 4})})
end

function Scene3D:transition()
    return {effect = self.effect, duration = 0.8, ease = 'sineInOut'}
end

function Scene3D:open()
    if scene.transitioning() or scene.top() ~= self then
        return
    end
    self.hooks = {}
    self.waited = 0
    self.village = Village(self)
    local options = self:transition()
    options.loading, options.loadingDelay, options.minimumLoadingTime = LoadingView('Village'), 0, 0.8
    scene.push(self.village, options)
end

-- The village tells each of its hooks as it runs.
function Scene3D:heard(hook)
    self.hooks[#self.hooks + 1] = hook
end

function Scene3D:update(dt)
    Scene3D.super.update(self, dt)
    if scene.transitioning() then
        self.waited = 0
        return
    end
    self.waited = self.waited + dt
    if self.auto and self.waited >= Scene3D.stay then
        self:open()
    end
    if self.village and #self.hooks > 0 then
        local ended = self.village.place.destroyed and 'its world ended with it' or 'its world still stands'
        self:status(string.format('The hooks of the village: %s, and %s', table.concat(self.hooks, ', '), ended))
    else
        self:status('The village is not loaded')
    end
end

return Scene3D
