-- Lights of nodes: a hero of a 2D node tree carries a torch whose flame node holds a `light2d`, and the walls, the crates, the bushes and a turning gate hold an `occluder2d`, so the light and every shadow follow the nodes and no code copies a place. A ring on the floor shows how much light `lighting2d.illuminateNodes` finds there.
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local m = require('haylen.math')
local nodes2d = require('haylen.nodes2d')
local particles2d = require('haylen.particles2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local LightingTest = require('categories.lighting-2d.lighting-test')
local Room = require('categories.lighting-2d.room')
local Town = require('categories.lighting-2d.town')

local Torch = haylen.class('Torch', LightingTest)

Torch.code = [[
local hero = tree:add({components = {skeleton2d = {}, animator2d = {}}})
local flame = hero:add({components = {light2d = {radius = 620, castsShadows = true}}})
tree:add({components = {occluder2d = {points = outline, cull = 'counterClockwise'}}})
hero.x = hero.x + 190 * dt  -- The light and its shadows follow the hero.
tree:draw()  -- In a lit canvas it draws the lights and the occluders too.
local seen = lighting2d.illuminateNodes(ambient, tree, x, y)]]

Torch.speed = 190
Torch.scale = 0.8
-- The walk carries a hero of scale 1 this many units a second, so the feet keep to the ground.
Torch.stride = 115
-- The place of the hand while it holds the torch up, in the space of the hero.
Torch.grip = {32, -114}
Torch.light = 1.5
Torch.radius = 620
Torch.walls = {{x = -380, y = -130, width = 420, height = 72}, {x = 380, y = 120, width = 420, height = 72}}
Torch.gate = {width = 250, height = 46, speed = 0.5}
Torch.props = {
    {kind = 'crate', x = -560, y = 230, size = 120},
    {kind = 'bush', x = 60, y = 410, size = 110},
    {kind = 'bush', x = -60, y = -430, size = 120},
    {kind = 'crate', x = 640, y = -250, size = 110},
}
-- The round that the hero walks on its own until the person moves the pointer.
Torch.round = {{-650, 40}, {-230, 40}, {-160, 290}, {700, 290}, {700, -60}, {230, -60}, {130, -235}, {-690, -235}}
-- The room that the body of the hero keeps from an obstacle: beside it, above it and below it, where the raised torch needs the most.
Torch.room = {side = 60, above = 20, below = 110}
Torch.probe = {x = 380, y = 20}
Torch.gait = {
    parameters = {walking = true},
    initial = 'walk',
    states = {idle = {clip = 'idle'}, walk = {clip = 'walk'}},
    transitions = {
        {from = 'idle', to = 'walk', when = 'walking', fade = 0.15},
        {from = 'walk', to = 'idle', when = 'not walking', fade = 0.15},
    },
}

function Torch:init(entry)
    Torch.super.init(self, entry)
    self.courtyard = Room()
    self.bricks = Room.bricks()
    self.ambientLight = '#FF1A2032'
    self.goal = 1
    self.turning = true
    self.obstacles = {}
end

function Torch:enter()
    self.tree = nodes2d.tree(scene.world(self))
    for index, wall in ipairs(Torch.walls) do
        self:addWall('wall' .. index, wall)
        self:block(wall.x, wall.y, wall.width, wall.height)
    end
    for index, prop in ipairs(Torch.props) do
        self:addProp('prop' .. index, prop)
        self:block(prop.x, prop.y, prop.size, prop.size)
    end
    self.gate = self:addWall('gate', {x = 0, y = 0, width = Torch.gate.width, height = Torch.gate.height})
    self:block(0, 0, Torch.gate.width, Torch.gate.width)
    self:addHero()

    self:frame{
        hint = 'The hero walks a round with a torch. Move the mouse, a finger, the arrows, WASD or a stick, and the hero follows. The shadows of the walls and of the turning gate follow the torch.',
        code = Torch.code,
        cursor = true,
        controls = {
            ui.toggle{id = 'shadows', text = 'The torch casts shadows', checked = true, onChange = function(event)
                self.light:set('castsShadows', event.checked)
            end},
            ui.toggle{id = 'gate', text = 'Turn the gate', checked = true, onChange = function(event)
                self.turning = event.checked
            end},
            ui.formField{label = 'Radius of the torch', ui.slider{id = 'radius', min = 200, max = 1000, value = Torch.radius, showValue = true, decimals = 0, onChange = function(event)
                self.light:set('radius', event.value)
            end}},
        },
    }
end

-- Adds a wall of bricks around its place, whose outline blocks the light and turns with its node.
function Torch:addWall(name, wall)
    local halfWidth, halfHeight = wall.width / 2, wall.height / 2
    local node = self.tree:add({name = name, x = wall.x, y = wall.y, layer = 2, components = {
        sprite2d = {size = {wall.width + 10, wall.height + 10}, color = Room.outlineColor},
        occluder2d = {points = {{-halfWidth, -halfHeight}, {halfWidth, -halfHeight}, {halfWidth, halfHeight}, {-halfWidth, halfHeight}}, cull = 'counterClockwise'},
    }})
    graphics2d.setTexture(node:component('sprite2d'), graphics.whiteTexture())
    local pixels = self.bricks.width / 128
    local face = node:add({name = 'bricks', layer = 1, components = {sprite2d = {size = {wall.width, wall.height}}}}):component('sprite2d')
    graphics2d.setTexture(face, self.bricks)
    face:set('source', {0, 0, wall.width * pixels, wall.height * pixels})
    return node
end

-- Adds a crate or a bush, whose outline Room gives around the origin.
function Torch:addProp(name, prop)
    local size = prop.size / Room.fill[prop.kind]
    local flat = Room.outline({kind = prop.kind, x = 0, y = 0, size = prop.size})
    local points = {}
    for index = 1, #flat, 2 do
        points[#points + 1] = {flat[index], flat[index + 1]}
    end
    self.tree:add({name = name, x = prop.x, y = prop.y, layer = 2, components = {
        sprite2d = {texture = Room.tileset, filter = 'linear', source = Room.sources[prop.kind], size = {size, size}},
        occluder2d = {points = points, cull = 'counterClockwise'},
    }})
end

-- Keeps the feet of the hero out of a box around a place, with the room that the body needs.
function Torch:block(x, y, width, height)
    local room = Torch.room
    self.obstacles[#self.obstacles + 1] = {left = x - width / 2 - room.side, right = x + width / 2 + room.side, top = y - height / 2 - room.above, bottom = y + height / 2 + room.below}
end

-- Adds the hero, whose front arm holds the torch up, with the stick and its flame and light as children that the hand carries.
function Torch:addHero()
    local start = Torch.round[#Torch.round]
    self.hero = self.tree:add({name = 'hero', x = start[1], y = start[2], scaleX = Torch.scale, scaleY = Torch.scale, layer = 5, components = {skeleton2d = {}, animator2d = {}}})
    self.animator = animation2d.animator(self.hero:component('animator2d'))
    self.animator.skeleton = assets.load('animation-2d/puppet.skeleton2d', 'skeleton2d', {filter = 'linear', mipmaps = true})
    self.animator.speed = Torch.speed / (Torch.stride * Torch.scale)
    self.animator:addLayer('flap', {clip = 'flap'})
    self.gait = animation.newStateGraph(Torch.gait):newPlayer(self.animator)
    self.animator.pose:setIkTarget('reach', Torch.grip[1], Torch.grip[2])
    self.animator.pose:setIkMix('reach', 1)
    self.animator.pose:setAttachment('frontHand', 'fist')

    self.torch = self.hero:add({name = 'torch', x = Torch.grip[1], y = Torch.grip[2], layer = 1, components = {
        sprite2d = {texture = 'lighting-2d/scenery.png', filter = 'linear', source = {1807, 4, 109, 312}, size = {28, 80}, pivot = {0.5, 0.6}},
        light2d = {radius = Torch.radius, color = '#FFFFB060', intensity = Torch.light, castsShadows = true, shadowFilter = 'pcf5', shadowSmoothness = 1},
    }})
    self.light = self.torch:component('light2d')
    local effects = assets.load(Town.effects, 'spriteAtlas2d', {filter = 'linear'})
    local flames = Town.flames(effects, 34, 22)
    flames.layer = 1
    particles2d.setEmitter(self.torch:add({name = 'flames', y = -44, components = {particles2d = {}}}):component('particles2d'), flames)
end

-- Walks toward the pointer once the person moved it, and along the round before that.
function Torch:walk(dt)
    local hero = self.hero
    local targetX, targetY = self.cursorX, self.cursorY
    if not self.pointer.moved then
        local goal = Torch.round[self.goal]
        targetX, targetY = goal[1], goal[2]
    end
    local dx, dy = targetX - hero.x, targetY - hero.y
    local distance = math.sqrt(dx * dx + dy * dy)
    local step = math.min(Torch.speed * dt, distance)
    local fromX, fromY = hero.x, hero.y
    if distance > 6 then
        hero.x, hero.y = self:keepOut(hero.x + dx / distance * step, hero.y + dy / distance * step)
    elseif not self.pointer.moved then
        self.goal = self.goal % #Torch.round + 1
    end

    -- The hero faces where the feet go, and stands once a wall or the end of the way stops them.
    local movedX, movedY = hero.x - fromX, hero.y - fromY
    if math.abs(movedX) > 0.25 * step and step > 0 then
        hero.scaleX = movedX > 0 and Torch.scale or -Torch.scale
    end
    self.gait:set('walking', not self.pointer.moved or movedX * movedX + movedY * movedY > (0.2 * Torch.speed * dt) ^ 2)
    self.gait:update(dt)
end

-- Returns the place outside every obstacle that lies nearest to a place, over the side that it entered least.
function Torch:keepOut(x, y)
    for _, box in ipairs(self.obstacles) do
        if x > box.left and x < box.right and y > box.top and y < box.bottom then
            local left, right, top, bottom = x - box.left, box.right - x, y - box.top, box.bottom - y
            local least = math.min(left, right, top, bottom)
            if least == left then
                x = box.left
            elseif least == right then
                x = box.right
            elseif least == top then
                y = box.top
            else
                y = box.bottom
            end
        end
    end
    return x, y
end

function Torch:update(dt)
    Torch.super.update(self, dt)
    if not self.area then
        return
    end
    self:walk(dt)
    if self.turning then
        self.gate.rotation = (self.gate.rotation + Torch.gate.speed * dt) % (2 * math.pi)
    end
    local x, y = self.animator.pose:point('hand')
    self.torch.x, self.torch.y = x, y
    self.light:set('intensity', Torch.light * lighting2d.flicker(haylen.elapsed(), {seed = 5}))

    local seen = lighting2d.illuminateNodes(self.ambientLight, self.tree, Torch.probe.x, Torch.probe.y)
    local share = math.floor(m.clamp(seen.r, 0, 1) * 100 + 0.5)
    self:status(string.format('The ring on the floor gets %d percent of the light, by the lights and the walls of the nodes.', share), share)
end

function Torch:draw(area)
    self.courtyard:drawFloor()
    graphics2d.drawRing(Torch.probe.x, Torch.probe.y, 26, 6, '#FFFFD060', {layer = 1, unshaded = true})
    self.tree:draw()
end

function Torch:ui()
    if not self.stage then
        return
    end
    Torch.super.ui(self)
    if self.statusValue then
        local x, y = self.camera:worldToScreen(Torch.probe.x, Torch.probe.y + 110)
        LightingTest.tag('Light in the ring', string.format('%d percent', self.statusValue), x, y, {0.5, 0.5})
    end
end

return Torch
