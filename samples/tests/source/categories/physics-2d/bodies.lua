-- Every shape a body can have: boxes, circles, capsules, convex and concave polygons on dynamic bodies, and a segment and a chain on static ones.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Bodies = haylen.class('Bodies', PhysicsTest)

Bodies.code = [[
local crate = physics2d.newBox({90, 72})  -- One shape serves every body that takes it.
world:addBody({shape = crate, density = 1, friction = 0.5})
world:addBody({shape = physics2d.newCircle(40), restitution = 0.3})
world:addBody({shape = physics2d.newCapsule({-40, 0}, {40, 0}, 26)})
world:addBody({shape = physics2d.newPolygon(points)})  -- A concave outline splits into convex pieces.
world:addBody({type = 'static', shape = physics2d.newSegment({600, 130}, {330, 290})})
world:addBody({type = 'static', shape = physics2d.newChain(outline)})]]

Bodies.ground = 330
Bodies.star = {{0, -62}, {17, -20}, {62, -16}, {27, 12}, {38, 57}, {0, 32}, {-38, 57}, {-27, 12}, {-62, -16}, {-17, -20}}
Bodies.pentagon = {{0, -46}, {44, -14}, {27, 38}, {-27, 38}, {-44, -14}}
Bodies.hills = {{-1600, 60}, {-760, 80}, {-660, 130}, {-580, 200}, {-500, 258}, {-420, 300}, {-330, Bodies.ground}}
Bodies.ramp = {600, 130, 330, 290}
Bodies.shapes = {
    box = physics2d.newBox({90, 72}),
    circle = physics2d.newCircle(40),
    capsule = physics2d.newCapsule({-40, 0}, {40, 0}, 26),
    polygon = physics2d.newPolygon(Bodies.pentagon),
    concave = physics2d.newPolygon(Bodies.star),
}
Bodies.view = {1300, 610}
Bodies.kinds = {
    box = {material = 'woodCrate'},
    circle = {material = 'red', spin = true},
    capsule = {material = 'blue'},
    polygon = {material = 'stone'},
    concave = {material = 'gold'},
    steel = {material = 'steelCrate'},
    ball = {material = 'yellow', spin = true},
}

function Bodies:enter()
    self:frame{
        code = Bodies.code,
        hint = 'Drag any body with the mouse or a finger. The buttons drop new bodies, and R or the X button starts over.',
        controls = {
            ui.button{id = 'box', text = 'Drop a crate', onClick = function() self:drop('box') end},
            ui.button{id = 'circle', text = 'Drop a ball', onClick = function() self:drop('circle') end},
            ui.button{id = 'capsule', text = 'Drop a capsule', onClick = function() self:drop('capsule') end},
            ui.button{id = 'polygon', text = 'Drop a pentagon', onClick = function() self:drop('polygon') end},
            ui.button{id = 'concave', text = 'Drop a star', onClick = function() self:drop('concave') end},
            ui.checkbox{id = 'debug', text = 'Show the physics shapes', onChange = function(event) self.debug = event.checked end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        focus = 'box',
        view = Bodies.view,
    }
    self.camera.position = {0, Bodies.ground + 60 - Bodies.view[2] / 2}
    self.random = m.random(3)
    self.hills = Scenery.newTerrain(Bodies.hills)
    self:build()
end

function Bodies:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    self.grab = Grab(self.world)
    self.bodies = {}

    self.world:addBody({type = 'static', shape = physics2d.newBox({8000, 60}), position = {0, Bodies.ground + 30}})
    self.world:addBody({type = 'static', shape = physics2d.newChain(Bodies.hills)})
    local ramp = self.world:addBody({type = 'static', shape = physics2d.newSegment({Bodies.ramp[1], Bodies.ramp[2]}, {Bodies.ramp[3], Bodies.ramp[4]})})
    Look.dress(ramp, 'wood', {thickness = 14})
    local post = self.world:addBody({type = 'static', shape = physics2d.newBox({24, Bodies.ground - Bodies.ramp[2] - 12}), position = {Bodies.ramp[1] - 6, (Bodies.ramp[2] + Bodies.ground) / 2 + 6}})
    Look.dress(post, 'darkWood')
    self.statics = {post, ramp}

    for index, kind in ipairs({'box', 'circle', 'capsule', 'polygon', 'concave', 'steel', 'ball'}) do
        self:drop(kind, -360 + index * 105, 120)
    end
end

function Bodies:drop(kind, x, y)
    local options = {position = {x or self.random:range(-300, 300), y or -260}, rotation = self.random:range(0, math.pi)}
    if kind == 'box' or kind == 'steel' then
        options.shape, options.density, options.friction = Bodies.shapes.box, 1, 0.5
    elseif kind == 'circle' or kind == 'ball' then
        options.shape, options.restitution = Bodies.shapes.circle, 0.3
    else
        options.shape = Bodies.shapes[kind]
    end
    local body = self.world:addBody(options)
    local look = Bodies.kinds[kind]
    Look.dress(body, look.material, {spin = look.spin, outline = kind == 'concave' and Bodies.star or nil})
    self.bodies[#self.bodies + 1] = body
end

function Bodies:update(dt)
    Bodies.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)
    self:status(string.format('%d bodies on the stage, simulated in %.1f ms a step.', self.world.bodyCount - 4, self:stepTime()))
end

function Bodies:fixedUpdate(step)
    self:simulate(self.world, step)
end

function Bodies:draw(area)
    Scenery.sky(self.camera, Bodies.ground)
    Scenery.ground(Bodies.ground)
    Scenery.drawTerrain(self.hills)
    Look.drawAll(self.statics)
    Look.drawAll(self.bodies, {layer = 1})
    self.grab:draw()
    if self.debug then
        self.world:debugDraw({layer = 20})
    end
end

return Bodies
