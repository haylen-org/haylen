-- Collision: particles hit a floor below their emitter, the walls of an area around it, or the shapes of a physics world given with `emitter:setCollisionWorld`, whose moves the emitter casts through the world in one batch. At the night festival a grinder sprays its sparks on the square, balls jump in a glass box and a pipe drips on a stone ball and on planks. The particles touch at their edge, so the balls stay whole inside their box, and a hit bounces, sticks or kills the particle, keeping the share `bounce` of its speed into the surface and losing the share `friction` along it.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Look = require('categories.physics-2d.look')
local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local Collision = haylen.class('Collision', ParticleTest)

Collision.code = [[
sparks:configure({collision = {type = 'floor', y = 560, bounce = 0.5, result = 'bounce'}})
balls:configure({collision = {type = 'bounds', area = {-230, -230, 460, 460}, bounce = 0.9}})
-- Particles touch at their edge, half their size from the center, or at "sizeScale" of it.
local drops = particles2d.newEmitter({texture = droplet, gravity = {0, 1000}})
drops:configure({collision = {type = 'world', bounce = 0.35, friction = 0.1}})
drops:setCollisionWorld(world)  -- The shapes of a physics world.]]

Collision.outcomes = {{id = 'bounce', text = 'Bounce'}, {id = 'stick', text = 'Stick'}, {id = 'die', text = 'Die'}}
Collision.floor = 360
Collision.spout = -200
-- The emitter of the balls stays at the origin, so the area of its walls, relative to it, is also where they are drawn.
Collision.area = {-230, -230, 460, 460}
-- The place of the grinder, whose disc throws the sparks at the spout, from the edge of the disc in its picture of 429 by 258 pixels.
Collision.grinder = {scale = 0.62, edge = {60, 196}}
Collision.ballSize = 64

-- Paints a ball of two tones and a highlight, lit from the top left, inside a dark outline that fades over a pixel, which the tints of the balls color.
function Collision.ballImage()
    local size = Collision.ballSize
    local image = graphics.newImage(size, size)
    local center, radius = size / 2, size / 2 - 1
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local dx, dy = x + 0.5 - center, y + 0.5 - center
            local distance = math.sqrt(dx * dx + dy * dy)
            local cover = m.clamp(radius - distance, 0, 1)
            if cover > 0 then
                local light = (-dx - dy) / (radius * 1.414)
                local tone = distance > radius - 4 and 0.16 or light > 0.15 and 1 or 0.78
                if distance < radius * 0.3 and dx < 0 and dy < 0 and math.sqrt((dx + radius * 0.35) ^ 2 + (dy + radius * 0.35) ^ 2) < radius * 0.16 then
                    tone = 1.15
                end
                image:setPixel(x, y, m.color(math.min(tone, 1), math.min(tone, 1), math.min(tone * 1.05, 1), cover))
            end
        end
    end
    return image
end

function Collision:init(entry)
    Collision.super.init(self, entry)
    self.festival = Festival()
    self.result = 'bounce'
    self.bounce = 0.5
    self.ballTexture = graphics.newTexture(Collision.ballImage(), {filter = 'linear'})

    self.sparks = particles2d.newEmitter(ParticleTest.look('spark-streak', {rate = 90, lifetime = {1.8, 2.6}, speed = {300, 650}, direction = 1.5708, spread = 1.8, gravity = {0, 1200}, startSize = 40, endSize = 20, alignToVelocity = true, stretch = 0.02, colors = {'#FFFFFFE0', '#FFFFC860', '#FFFF7A28', '#00A02000'}, collision = self:floorCollision(), blend = 'additive', maxParticles = 512, layer = 2, seed = 231}))
    self.sparks.x, self.sparks.y = -640, Collision.spout

    self.balls = particles2d.newEmitter({texture = self.ballTexture, rate = 6, lifetime = {6, 8}, speed = {300, 600}, spread = m.tau, gravity = {0, 500}, startSize = 44, endSize = 44, colors = {'#00FFFFFF', '#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}, colorTimes = {0, 0.05, 0.9, 1}, tints = {'#FFFF8080', '#FFFFD060', '#FF80E0A0', '#FF80B0FF', '#FFD090FF'}, collision = {type = 'bounds', area = Collision.area, bounce = 0.9}, maxParticles = 64, layer = 2, seed = 232})

    self.drops = particles2d.newEmitter(ParticleTest.look('droplet', {rate = 110, lifetime = 2.6, speed = {60, 120}, direction = 1.5708, spread = 0.1, gravity = {0, 1000}, startSize = 26, endSize = 20, colors = {'#FFA0D0FF', '#FFA0D0FF', '#0080B0FF'}, colorTimes = {0, 0.8, 1}, shape = 'rectangle', shapeSize = {230, 4}, collision = {type = 'world', bounce = 0.35, friction = 0.1}, maxParticles = 512, layer = 2, seed = 233}))
    self.drops.x, self.drops.y = 640, -480

    self.emitters = {self.sparks, self.balls, self.drops}
end

-- The drops hit the bodies of the physics world of the scene, which the scene holds from its load.
function Collision:load()
    self.world = physics2d.world(scene.world(self))
    self.round = self.world:addBody({type = 'static', shape = physics2d.newCircle(70), position = {540, -170}})
    self.plank = self.world:addBody({type = 'static', shape = physics2d.newBox({280, 24}), position = {790, -10}, rotation = -0.35})
    self.paddle = self.world:addBody({type = 'kinematic', shape = physics2d.newBox({280, 22}), position = {600, 190}, angularVelocity = 1.2})
    self.base = self.world:addBody({type = 'static', shape = physics2d.newBox({1700, 200}), position = {500, Collision.floor + 100}})
    self.drops:setCollisionWorld(self.world)
end

-- Returns the floor of the sparks, whose height is relative to their emitter, with the result and the bounce of the controls.
function Collision:floorCollision()
    return {type = 'floor', y = Collision.floor - Collision.spout, bounce = self.bounce, friction = 0.2, result = self.result}
end

function Collision:enter()
    self:frame{
        hint = 'The sparks hit a floor, the balls stay inside the walls of the box and the drops hit the circle, the plank, the turning paddle and the ground of a physics world.',
        code = Collision.code,
        controls = {
            ui.formField{label = 'What a spark does on the floor', ui.radioGroup{id = 'result', items = Collision.outcomes, selected = self.result, onChange = function(event)
                self.result = event.selected
                self.sparks:configure({collision = self:floorCollision()})
            end}},
            ui.formField{label = 'Bounce of the sparks', ui.slider{id = 'bounce', min = 0, max = 1.2, value = self.bounce, showValue = true, onChange = function(event)
                self.bounce = event.value
                self.sparks:configure({collision = self:floorCollision()})
            end}},
        },
        focus = 'result',
    }
end

function Collision:fixedUpdate(step)
    self.world:step(step)
end

function Collision:update(dt)
    Collision.super.update(self, dt)
    self.festival:update(dt)
    ParticleTest.updateAll(self.emitters, dt)
    self:report('Sparks %s on the floor with a bounce of %.2f, %d balls bounce in their box, and %d drops hit %d bodies.', self.result == 'bounce' and 'bounce' or self.result == 'stick' and 'stick' or 'die', self.bounce, self.balls.count, self.drops.count, self.world.bodyCount)
end

function Collision:draw(area)
    local floor, walls = Collision.floor, Collision.area
    self.festival:draw(floor)

    -- The disc of the grinder cuts a steel bar on a post.
    local grinder, x, y = Collision.grinder, self.sparks.x, self.sparks.y
    Festival.post(x - 120, y + 14, floor + 24, 26, 0)
    Look.block(x - 70, y + 8, 200, 30, 'steel', 1)
    ParticleTest.prop('grinder', x - grinder.edge[1] * grinder.scale, y - grinder.edge[2] * grinder.scale, grinder.scale, {pivotX = 0, pivotY = 0, layer = 3})

    Festival.post(walls[1] + 50, walls[2] + walls[4], floor + 24, 30, 0)
    Festival.post(walls[1] + walls[3] - 50, walls[2] + walls[4], floor + 24, 30, 0)
    Festival.board(walls, '#C0161436', 1)

    -- The drops fall from holes in a pipe on the bodies, which wear the stone and wood of the physics tests, turned with them.
    graphics2d.drawShape({self.drops.x - 260, self.drops.y - 34, 520, 40}, {radius = 14, color = '#FF7F8CA8', borderWidth = 6, borderColor = Festival.outline, layer = 3})
    graphics2d.drawRect({self.drops.x - 240, self.drops.y - 24, 480, 7}, '#80FFFFFF', {layer = 3})
    for _, body in ipairs({self.round, self.plank, self.paddle}) do
        Festival.post(body.x, body.y, floor + 24, 26, 0)
    end
    Look.disc(self.round.x, self.round.y, 70, 'stone', 3)
    Look.block(self.plank.x, self.plank.y, 280, 24, 'wood', 3, self.plank.rotation)
    Look.block(self.paddle.x, self.paddle.y, 280, 22, 'darkWood', 3, self.paddle.rotation)
    ParticleTest.drawAll(self.emitters)
    Festival.caption('Floor', -640, floor + 48, "type = 'floor'")
    Festival.caption('Walls', 0, floor + 48, "type = 'bounds'")
    Festival.caption('Bodies', 640, floor + 48, "type = 'world'")
end

return Collision
