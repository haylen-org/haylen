-- The app of the context loss check of the web: it clears the canvas to magenta, shows a green circle that it draws into a render target once with a shader of its content, which it loads at once as it starts, fills a corner with a blue texture that it makes from pixels and draws a red box of 3D under a sun in another corner, so `haylen engine test --target web` sees that the app goes on with its state on the context that the browser restored, with its texture and its box back and its render target drawn again. When another graphics API takes over, it saves its place before it starts again and tells that it found it.
local assets = require('haylen.assets')
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local log = require('haylen.log')
local m = require('haylen.math')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local size = 256
local target = graphics.newRenderTarget(size, size)
local corner = graphics.newTexture(32, 32, {pixels = string.rep('\0\0\255\255', 32 * 32)})
local signal = graphics2d.newMaterial(assets.shader('shaders/signal.shader'))
local camera = graphics2d.newCamera()
camera.x = size / 2
camera.y = size / 2
local drawn = false

local Check = {}

function Check.holds(list, value)
    for _, item in ipairs(list) do
        if item == value then
            return true
        end
    end
    return false
end

-- The box shows its red only in the light of the sun, since nothing else lights its world, and only once its mesh, its shaders and the shadow maps of the sun work.
local view = graphics3d.newCamera({position = m.vec3(0, 0, 2), viewport = {x = 0, y = 0.75, width = 0.25, height = 0.25}, samples = 1, post = {toneMapping = 'none'}})

log.info('The context loss check is ready.')

local place = storage.slotExists('place') and storage.readSlot('place')
if place and place.api == graphics.apiName() then
    log.info(string.format('The app found its place on %s.', place.api))
end

events.on('graphicsChanged', function(changed)
    storage.writeSlot('place', {api = changed.api})
    log.info(string.format('The app starts again on %s.', changed.api))
end)

events.on('graphicsRestored', function(restored)
    drawn = false
    log.info(string.format('The app goes on: render target empty %s, texture empty %s.', Check.holds(restored.renderTargets, target), Check.holds(restored.textures, corner)))
end)

scene.push({
    enter = function(self)
        self.world = graphics3d.renderWorld(scene.world(self))
        self.world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {graphics3d.newMaterial({baseColor = '#FFFF0000', roughness = 1})}})
        self.world:addLight({type = 'directional', intensity = 4, direction = m.vec3(0, 0, -1), castsShadows = true})
    end,
    render = function(self)
        graphics3d.render(self.world, view)
        if not drawn then
            graphics2d.beginTarget(target, camera, {clear = '#FFFF00FF'})
            graphics2d.drawCircle(size / 2, size / 2, size / 2, '#FFFFFFFF', {material = signal})
            drawn = true
        end

        graphics2d.beginScreen()
        local bounds = graphics2d.canvasBounds()
        graphics2d.draw(target.texture, bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
        graphics2d.draw(corner, bounds.x, bounds.y, {pivotX = 0, pivotY = 0})
    end,
})
