# 📦 Crates that fall and a hand that drags them

Crates and balls fall on the ground and pile up. Drag one with the mouse or a finger, and press Space to drop another. Each hard hit flashes the body.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'drop', type = 'button', bindings = {'key:space', 'button:south'}}}})

local Yard = {}

function Yard:load()
    self.world = physics2d.world(scene.world(self), {interpolate = true})
    self.world:addBody({type = 'static', shape = physics2d.newChain({{-800, -400}, {-800, 400}, {800, 400}, {800, -400}}), friction = 0.8})
    self.hand = self.world:addGrabber({pickRadius = 24, strength = 30})
    self.camera = graphics2d.newCamera()

    -- One shape serves every body that has its size.
    self.box, self.ball = physics2d.newBox({80, 80}), physics2d.newCircle(40)
    self.things = {}
    for index = 1, 12 do
        self:drop(math.random(-500, 500), -index * 100)
    end

    self.world:on('hit', function(contact)
        self:flash(contact.first)
        self:flash(contact.second)
    end, {owner = self})
end

function Yard:drop(x, y)
    local round = #self.things % 3 == 0
    local body = self.world:addBody({position = {x, y}, shape = round and self.ball or self.box, density = 1, friction = 0.6, restitution = round and 0.5 or 0.1, hitEvents = true})
    self.things[#self.things + 1] = {body = body, round = round, flash = 0}
end

function Yard:flash(body)
    for _, thing in ipairs(self.things) do
        if thing.body == body then
            thing.flash = 0.2
        end
    end
end

function Yard:update(dt)
    local x, y = self.camera:screenToWorld(input.mousePosition())
    if input.mousePressed('left') then
        self.hand:grab({x, y})
    elseif input.mouseReleased('left') then
        self.hand:release()
    end
    self.hand:moveTo({x, y})

    if input.pressed('drop') then
        self:drop(0, -350)
    end
    for _, thing in ipairs(self.things) do
        thing.flash = math.max(0, thing.flash - dt)
    end
end

function Yard:fixedUpdate(step)
    self.world:step(step)
end

function Yard:render()
    graphics2d.beginWorld(self.camera)
    graphics2d.drawRect({-800, 400, 1600, 20}, '#6FA352')
    for _, thing in ipairs(self.things) do
        local place, rotation = thing.body:renderTransform()
        local color = thing.flash > 0 and '#FFFFFF' or thing.round and '#4AA3F0' or '#D89A4A'
        graphics2d.pushTransform(m.transform2d({x = place.x, y = place.y, rotation = rotation}))
        if thing.round then
            graphics2d.drawCircle(0, 0, 40, color)
        else
            graphics2d.drawRect({-40, -40, 80, 80}, color)
        end
        graphics2d.popTransform()
    end
end

scene.push(Yard)
```

- The world moves only when the scene steps it, in `fixedUpdate`.
- In 2D the `y` axis points down, so a body above the ground has a smaller `y`.

Read more in the [physics guide](../2d/physics.md) and the [reference of `haylen.physics2d`](../lua-api/physics2d.md).
