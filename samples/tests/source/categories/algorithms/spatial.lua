-- The four spatial structures of `spatial2d` holding the boxes of hundreds of fish that swim in a pond, and answering area, circle, point, ray and nearest queries under the pointer, which light up the fish they find.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local profiler = require('haylen.debug')
local spatial2d = require('haylen.spatial2d')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')

local Spatial = haylen.class('Spatial', AlgorithmTest)

Spatial.code = [[
local hash = spatial2d.newHashGrid(80)  -- Or newQuadTree, newAabbTree and newKdTree.
hash:set(fish, {fish.x - 24, fish.y - 17, 48, 34})  -- Setting it again moves it.
local inside = hash:query({x - 150, y - 100, 300, 200})
local around, nearest = hash:queryCircle({center = {x, y}, radius = 150}), hash:kNearest({x, y}, 5)
local hits = hash:raycast(m.ray2dBetween({-776, 0}, {x, y}), {limit = 3})  -- Each hit holds its value.]]

local kCount = 190
local kArea = {-776, -412, 1552, 824}
-- The fish swim inside this distance from the middle of the pond.
local kReach = {740, 386}
-- The sheet of the pond holds three kinds of fish that look right, each with six frames of 128 by 80 pixels, whose body fills this share of a frame, then a lily pad and its blossom.
local kFrame, kFrames, kKinds, kBody = {128, 80}, 6, 3, {0.69, 0.82}
local kFrameRate = 9
local kPad, kBlossom = {2, 94, 252, 236}, {260, 86, 126, 122}
local kPads = {{-690, -330, 150, 0.4, true}, {-590, -372, 96, 2.1}, {-716, -226, 84, 4}, {690, 326, 160, 3.4, true}, {578, 366, 92, 1}, {712, 214, 88, 5.2}, {-700, 350, 110, 1.4}, {704, -350, 104, 2.8}}
local kHashCell = 80
local kStructures = {
    {id = 'hash', text = 'Spatial hash'},
    {id = 'quad', text = 'Quadtree'},
    {id = 'aabb', text = 'Dynamic AABB tree'},
    {id = 'kd', text = 'K-d tree'},
}
local kQueries = {
    {id = 'rect', text = 'Rectangle'},
    {id = 'circle', text = 'Circle'},
    {id = 'point', text = 'Point'},
    {id = 'ray', text = 'Ray, three hits'},
    {id = 'nearest', text = 'Five nearest'},
}

function Spatial:enter()
    self:frame{
        hint = 'The query follows the pointer and lights up the fish whose boxes it finds. Q and E or the shoulder buttons switch the query, and the boxes of the swimming fish update the structure every frame.',
        code = Spatial.code,
        controls = {
            ui.combo{id = 'structure', accessibilityLabel = 'Structure', items = kStructures, selected = 'hash', onChange = function(event) self:use(event.selected) end},
            ui.radioGroup{id = 'query', items = kQueries, selected = 'rect', onChange = function(event) self.query = event.selected end},
            ui.toggle{id = 'moving', text = 'Swimming fish', checked = true, onChange = function(event) self.moving = event.checked end},
        },
        focus = 'structure',
    }
    self.query, self.moving = 'rect', true
    self.random = m.random(73)
    self.queryX, self.queryY = 0, 0
    self.rect = {0, 0, 0, 0}
    self.plainBox = {radius = 5, color = '#00000000', borderWidth = 1.5, borderColor = '#58E8FBFF', layer = 1}
    self.litBox = {radius = 5, color = '#70FFE07A', borderWidth = 3, borderColor = '#FFFFD84A', layer = 3}
    self.floor = assets.texture('stress/pond/pond-floor.png', {filter = 'linear', wrap = 'repeat'})
    self.pond = assets.texture('stress/pond/pond.png', {filter = 'linear', mipmaps = true})
    self.sprite = {source = {0, 0, kFrame[1], kFrame[2]}, width = 0, height = 0, rotation = 0, flipHorizontal = false, color = nil, layer = 0}
    self.time = 0
    self.entities = {}
    for index = 1, kCount do
        local width = self.random:range(30, 72)
        local side = self.random:chance(0.5) and 1 or -1
        self.entities[index] = {id = index, kind = index % kKinds, phase = self.random:range(0, kFrames), x = self.random:range(-700, 700), y = self.random:range(-360, 360), width = width, height = width * 0.72, vx = self.random:range(24, 78) * side, vy = self.random:range(-20, 20)}
    end
    self:use('hash')
end

function Spatial:use(kind)
    self.kind = kind
    if kind == 'hash' then
        self.structure = spatial2d.newHashGrid(kHashCell)
    elseif kind == 'quad' then
        self.structure = spatial2d.newQuadTree(kArea, {maxEntries = 6, maxDepth = 7})
    elseif kind == 'aabb' then
        self.structure = spatial2d.newAabbTree(6)
    else
        self.structure = spatial2d.newKdTree()
    end
    self:store()
end

-- Boxes live as rectangles in the first three structures and as circles around their centers in the k-d tree, which rebuilds after they move.
function Spatial:store()
    local structure = self.structure
    for _, entity in ipairs(self.entities) do
        if self.kind == 'kd' then
            structure:set(entity, {entity.x, entity.y}, math.max(entity.width, entity.height) / 2)
        else
            structure:set(entity, {entity.x - entity.width / 2, entity.y - entity.height / 2, entity.width, entity.height})
        end
    end
    if self.kind == 'kd' then
        structure:build()
    end
end

function Spatial:move(dt)
    for _, entity in ipairs(self.entities) do
        entity.x, entity.y = entity.x + entity.vx * dt, entity.y + entity.vy * dt
        if math.abs(entity.x) > kReach[1] then
            entity.vx = entity.x > 0 and -math.abs(entity.vx) or math.abs(entity.vx)
        end
        if math.abs(entity.y) > kReach[2] then
            entity.vy = entity.y > 0 and -math.abs(entity.vy) or math.abs(entity.vy)
        end
    end
end

function Spatial:ask(x, y)
    local structure = self.structure
    if self.query == 'rect' then
        return structure:query({x - 150, y - 100, 300, 200})
    elseif self.query == 'circle' then
        return structure:queryCircle({center = {x, y}, radius = 150})
    elseif self.query == 'point' then
        return structure:queryPoint({x, y})
    elseif self.query == 'ray' then
        local hits, values = structure:raycast(m.ray2dBetween({kArea[1], 0}, {x, y}), {limit = 3}), {}
        for index, hit in ipairs(hits) do
            values[index] = hit.value
        end
        self.hits = hits
        return values
    end
    return structure:kNearest({x, y}, 5)
end

-- Each structure reports its own shape: the hash its cell size, the quadtree its quadrants and the AABB tree its height.
function Spatial:detail()
    local structure = self.structure
    if self.kind == 'hash' then
        return string.format('cells of %d units', structure.cellSize)
    elseif self.kind == 'quad' then
        return string.format('%d quadrants', structure.nodeCount)
    elseif self.kind == 'aabb' then
        return string.format('a tree %d levels high', structure.height)
    end
    return structure.built and 'the tree built' or 'the tree not built yet'
end

function Spatial:update(dt)
    Spatial.super.update(self, dt)
    if input.pressed('next') or input.pressed('previous') then
        local step = input.pressed('next') and 1 or -1
        for index, query in ipairs(kQueries) do
            if query.id == self.query then
                self.query = kQueries[(index - 1 + step) % #kQueries + 1].id
                self:set('query', {selected = self.query})
                break
            end
        end
    end
    if self.moving then
        self.time = self.time + dt
        self:move(dt)
        profiler.beginScope('spatialUpdate')
        self:store()
        profiler.endScope()
    end
    self.hits = nil
    profiler.beginScope('spatialQuery')
    -- The query sits in the middle until the pointer comes over the play area.
    self.queryX, self.queryY = self:aim(0, 0)
    self.found = self:ask(self.queryX, self.queryY)
    profiler.endScope()

    local structure = self.structure
    self:status(string.format('The boxes of %d fish are stored with %s, and the query found %d, updated in %s and asked in %s.', structure.size, self:detail(), #self.found, AlgorithmTest.milliseconds(self:timing('spatialUpdate')), AlgorithmTest.milliseconds(self:timing('spatialQuery'))))
end

-- Draws a fish turned a little the way it swims, with its body as wide as its box.
function Spatial:drawFish(entity, lit)
    local sprite, source = self.sprite, self.sprite.source
    source[1] = (entity.kind * kFrames + math.floor(self.time * kFrameRate + entity.phase) % kFrames) * kFrame[1]
    sprite.width, sprite.height = entity.width / kBody[1], entity.height / kBody[2]
    sprite.flipHorizontal = entity.vx < 0
    sprite.rotation = math.atan(entity.vy, math.abs(entity.vx)) * (entity.vx < 0 and -1 or 1) * 0.6
    sprite.color, sprite.layer = lit and '#FFFFFFFF' or '#FFB4CCD6', lit and 4 or 2
    graphics2d.draw(self.pond, entity.x, entity.y, sprite)
end

-- The floor of the pond with the cells of the hash over it, in a frame with lily pads along its shore.
function Spatial:drawPond()
    local left, top, width, height = kArea[1], kArea[2], kArea[3], kArea[4]
    graphics2d.draw(self.floor, left, top, {source = {0, 0, width * 1.1, height * 1.1}, width = width, height = height, pivotX = 0, pivotY = 0, color = '#FFC4D8E0', layer = -1})
    if self.kind == 'hash' then
        for x = left + kHashCell, left + width - 1, kHashCell do
            graphics2d.drawLine(x, top, x, top + height, 1.5, '#48D8F6FF')
        end
        for y = top + kHashCell, top + height - 1, kHashCell do
            graphics2d.drawLine(left, y, left + width, y, 1.5, '#48D8F6FF')
        end
    end
    for _, pad in ipairs(kPads) do
        local x, y, size, turn, blossom = pad[1], pad[2], pad[3], pad[4], pad[5]
        graphics2d.draw(self.pond, x + 5, y + 9, {source = kPad, width = size, height = size * kPad[4] / kPad[3], rotation = turn, color = '#50001018', layer = 5})
        graphics2d.draw(self.pond, x, y, {source = kPad, width = size, height = size * kPad[4] / kPad[3], rotation = turn, layer = 6})
        if blossom then
            graphics2d.draw(self.pond, x - 8, y - 8, {source = kBlossom, width = size * 0.5, height = size * 0.5 * kBlossom[4] / kBlossom[3], layer = 7})
        end
    end
    Art.frame(kArea, 8)
end

function Spatial:draw(area)
    local found = {}
    for _, entity in ipairs(self.found) do
        found[entity] = true
    end
    self:drawPond()
    local plain, lit, rect = self.plainBox, self.litBox, self.rect
    for _, entity in ipairs(self.entities) do
        rect[1], rect[2], rect[3], rect[4] = entity.x - entity.width / 2, entity.y - entity.height / 2, entity.width, entity.height
        graphics2d.drawShape(rect, found[entity] and lit or plain)
        self:drawFish(entity, found[entity])
    end
    self:drawQuery()
end

-- Draws the shape that the query asks about, over the fish.
function Spatial:drawQuery()
    local x, y = self.queryX, self.queryY
    local edge = {width = 5, color = '#FFFFFFFF', closed = true, dashes = {16, 10}, layer = 9}
    if self.query == 'rect' then
        graphics2d.drawStroke({x - 150, y - 100, x + 150, y - 100, x + 150, y + 100, x - 150, y + 100}, edge)
    elseif self.query == 'circle' then
        local ring = {}
        for step = 0, 47 do
            ring[#ring + 1] = x + math.cos(step / 48 * math.pi * 2) * 150
            ring[#ring + 1] = y + math.sin(step / 48 * math.pi * 2) * 150
        end
        graphics2d.drawStroke(ring, edge)
    elseif self.query == 'ray' then
        graphics2d.drawStroke({kArea[1], 0, x, y}, {width = 5, color = '#FFFFFFFF', cap = 'round', layer = 9})
        for _, hit in ipairs(self.hits or {}) do
            graphics2d.drawShape({hit.point.x - 11, hit.point.y - 11, 22, 22}, {kind = 'ellipse', color = '#FFFF6B5E', borderWidth = 2, borderColor = '#FF15172A', layer = 10})
        end
    elseif self.query == 'nearest' then
        for _, entity in ipairs(self.found) do
            graphics2d.drawStroke({x, y, entity.x, entity.y}, {width = 4, color = '#FFFFFFFF', cap = 'round', layer = 9})
        end
    end
    graphics2d.drawShape({x - 9, y - 9, 18, 18}, {kind = 'ellipse', color = '#FFFFFFFF', borderWidth = 2, borderColor = '#FF15172A', layer = 10})
end

return Spatial
