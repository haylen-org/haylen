-- The project of the 3D of the editor check of the web, which brings no shaders of its own: it makes a material of a surface shader of the engine as its scene enters, before any frame, and draws it beside a plain one, so `haylen engine test --target web` reads from the global `views` that the page brought the shaders of both.
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

views = 0

scene.push({
    enter = function(self)
        self.world = graphics3d.renderWorld(scene.world(self))
        self.camera = graphics3d.newCamera({position = m.vec3(0, 0, 4)})

        local box = graphics3d.newMesh(graphics3d.primitives.box())
        self.world:add({mesh = box, transform = m.compose({-1, 0, 0}), materials = {graphics3d.newMaterial()}})
        self.world:add({mesh = box, transform = m.compose({1, 0, 0}), materials = {graphics3d.newMaterial({preset = 'dissolve'})}})
        self.world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0, -1, -1)})
    end,
    update = function()
        views = math.max(views, graphics3d.stats().views)
    end,
    render = function(self)
        graphics3d.render(self.world, self.camera)
    end,
})
