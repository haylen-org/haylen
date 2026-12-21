-- The scene of the tests of the extension points of the 3D renderer on the plinth of the 3D stage: a corner of two walls with a stack of crates, spheres of chrome, plastic and clay on a plate of polished steel, a fence of thin posts with a wire, two glowing lamps and a frame of thin bars that turns, so every effect of the screen, antialiasing, effect of the lens and tone mapping has something to change. Each pane of a test builds it in its own world, and the title of each pane names what its camera draws with.
local haylen = require('haylen')
local m = require('haylen.math')

local shapes = require('categories.graphics-3d.shapes')

local RenderGallery = haylen.class('RenderGallery')

-- The box of the world that the cameras frame, and the height the frame of bars turns at.
RenderGallery.bounds = m.box3d({-4.5, 0, -3}, {4.5, 2.6, 3})
RenderGallery.frameHeight = 1.2

-- The plinth under the whole scene, which a test that frames a part of the scene still puts under all of it.
RenderGallery.plinth = {size = m.vec2(12, 9), center = m.vec2(0, 0)}

-- The radius of the ball that the person moves, and the part of the floor it rolls over.
RenderGallery.ballRadius = 0.35
RenderGallery.ballBox = m.box3d({-4, RenderGallery.ballRadius, -2.6}, {4, RenderGallery.ballRadius, 2.6})

-- Builds the scene in the world of a pane of the stage of the test, in the materials of its palette, and keeps the frame of bars that turns. The test puts the plinth under every pane once.
function RenderGallery:init(test, pane)
    local world = test:renderWorld(pane)
    local box = shapes.box(1)
    local wall = test:material('stone')
    local wood = test:material('wood')
    world:add({mesh = box, materials = {wall}, transform = m.compose({0, 1.4, -3}, nil, {9, 2.8, 0.25})})
    world:add({mesh = box, materials = {wall}, transform = m.compose({-4.5, 1.4, -0.5}, nil, {0.25, 2.8, 5})})

    -- A plate of polished steel lies under the spheres, so the reflections of the floor have a mirror to show in.
    world:add({mesh = box, materials = {test:material('metal')}, transform = m.compose({-0.5, 0.01, -1.4}, nil, {3.6, 0.02, 1.6}), castsShadows = false})

    -- The crates stand in the corner, where the walls and the floor meet, as ambient occlusion and contact shadows show best.
    for index, crate in ipairs({{-3.7, 0.35, -2.2, 0.7}, {-2.9, 0.3, -2.3, 0.6}, {-3.6, 0.95, -2.2, 0.5}}) do
        world:add({mesh = box, materials = {wood}, transform = m.compose({crate[1], crate[2], crate[3]}, m.fromAxisAngle(m.up(), index * 0.3), {crate[4], crate[4], crate[4]})})
    end

    -- The spheres are chrome, red plastic and matte violet clay.
    for _, sphere in ipairs({{point = {-1.6, 0.45, -1.2}, paint = 'metal'}, {point = {-0.5, 0.45, -1.7}, paint = 'bad'}, {point = {0.6, 0.45, -1.3}, paint = 'soft'}}) do
        world:add({mesh = shapes.sphere(0.45), materials = {test:material(sphere.paint)}, transform = m.compose(sphere.point)})
    end

    -- The fence of thin posts and its wire show the steps along every edge against the bright plinth.
    for index = 0, 11 do
        world:add({mesh = box, materials = {wood}, transform = m.compose({1.4 + index * 0.25, 0.6, 1.8}, nil, {0.05, 1.2, 0.05})})
    end
    world:add({mesh = box, materials = {test:material('rubber')}, transform = m.compose({2.8, 1.05, 1.8}, m.fromAxisAngle(m.vec3(0, 0, 1), 0.08), {3.2, 0.02, 0.02})})

    -- The bulbs of the lamps glow far above white, so the effects of the lens have bright light to spread.
    local glow = test:material('accent', {emissive = 24})
    for _, x in ipairs({1.6, 3.8}) do
        world:add({mesh = box, materials = {wood}, transform = m.compose({x, 0.9, -2.4}, nil, {0.08, 1.8, 0.08})})
        world:add({mesh = shapes.sphere(0.16), materials = {glow}, transform = m.compose({x, 1.9, -2.4})})
        world:addLight({type = 'point', color = {r = 1, g = 0.78, b = 0.5, a = 1}, intensity = 8, position = m.vec3(x, 1.9, -2.4), range = 5})
    end
    self.ball = world:add({mesh = shapes.sphere(RenderGallery.ballRadius), materials = {test:material('body')}})
    self.bars = {}
    for index = 1, 4 do
        self.bars[index] = world:add({mesh = box, materials = {test:material('accent')}})
    end
end

-- Turns the frame of bars to the angle, a square whose thin sides cross the view at every slope.
function RenderGallery:turn(angle)
    local spin = m.fromAxisAngle(m.vec3(0.2, 1, 0.1):normalized(), angle)
    local center = m.vec3(2.6, RenderGallery.frameHeight, 0)
    for index, bar in ipairs(self.bars) do
        local side = (index - 1) * math.pi / 2
        local offset = spin:rotate(m.vec3(math.cos(side) * 0.7, math.sin(side) * 0.7, 0))
        local along = spin * m.fromAxisAngle(m.vec3(0, 0, 1), side + math.pi / 2)
        bar.transform = m.compose(center + offset, along, {1.44, 0.04, 0.04})
    end
end

function RenderGallery:placeBall(point)
    self.ball.transform = m.compose(point)
end

-- The point of the floor under the ray of a tap or of the action button, inside the part of the floor the ball rolls over, or `nil` when the ray misses the floor.
function RenderGallery.ballPoint(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.up(), m.vec3(0, RenderGallery.ballRadius, 0)))
    if not hit then
        return nil
    end
    local box = RenderGallery.ballBox
    return m.vec3(m.clamp(hit.point.x, box.min.x, box.max.x), RenderGallery.ballRadius, m.clamp(hit.point.z, box.min.z, box.max.z))
end

-- The names of a list as the code card writes them.
function RenderGallery.listCode(names)
    local quoted = {}
    for index, name in ipairs(names) do
        quoted[index] = string.format("'%s'", name)
    end
    return '{' .. table.concat(quoted, ', ') .. '}'
end

return RenderGallery
