-- Models of 3D as sprites of a board of 2D: buddies of a glTF file that a model atlas draws into the cells of its page, walking laps in the four lanes of a track between trees that are plain pictures, all the same way round and past one finish line, with a soft ellipse of the 2D renderer under their feet. The person picks how many walk and the angle that the atlas looks from, lets the whole crowd march as fifty sprites of one cell, turns on the shadow that each model casts on itself, holds the models still and shows the cells of the atlas beside the board.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')

local ModelAtlas = haylen.class('ModelAtlas', Test)

ModelAtlas.width = 1240
ModelAtlas.height = 600
ModelAtlas.unitsPerMeter = 62

ModelAtlas.counts = {{id = '6', text = '6 models'}, {id = '16', text = '16 models'}, {id = '32', text = '32 models'}}
ModelAtlas.angles = {{id = '20', text = '20 degrees'}, {id = '35', text = '35 degrees'}, {id = '55', text = '55 degrees'}}

-- The middle of the board and the left side of the card of the cells in units of the view, so nothing of the board lies under the card.
ModelAtlas.middle = -140
ModelAtlas.cardAt = 352

-- The trees of the board by the places of their trunks on the ground, in meters from the middle, and their heights in units of the board.
ModelAtlas.trees = {{-6.4, -5.2, 176}, {-2.2, -5.8, 150}, {3.1, -5.4, 168}, {6.6, -3.6, 184}, {-6.9, 1.4, 170}, {0, 0, 196}, {6.9, 3.2, 160}, {-3.6, 5.2, 158}}
ModelAtlas.tufts = {{-6.9, -2.2}, {-5.6, 4.3}, {0.9, 0.7}, {6.8, 0.6}, {1.2, 5.9}, {-0.9, -0.6}, {5.4, -5.6}, {0.4, -6.1}}

-- The march of the crowd: its files, spread over the width of the view and a file more, its rows, the room between two of them and the speed, in meters.
ModelAtlas.files = 10
ModelAtlas.rows = 5
ModelAtlas.gap = 1.7
ModelAtlas.marchSpeed = 0.9

-- The track: its lanes, the radius of the middle of the first one and the width of each, in meters, and how much longer than deep it is. Everybody walks at one speed in meters per second, so the outer lanes take longer for a lap, and the finish line crosses the lanes at the front.
ModelAtlas.track = {lanes = 4, first = 1.95, width = 1.1, stretch = 1.15, line = 0.06, speed = 0.95, finish = 0.22}
ModelAtlas.shadow = '#4D10240F'
ModelAtlas.grass = '#FF6FA857'
ModelAtlas.lightGrass = '#FF7DB663'
ModelAtlas.clay = '#FFD08A5E'
ModelAtlas.chalk = '#FFF7EFE2'

ModelAtlas.source = [[
local atlas = graphics3d.newModelAtlas({unitsPerMeter = %d, pitch = math.rad(%d), shadows = %s, owner = self})
local buddy = atlas:addModel(assets.load('animation-3d/buddy.glb'))
animation3d.animator(buddy.node:component('animator3d')).clip = 'walk'
buddy.node.rotation = m.fromAxisAngle(m.up(), heading)
graphics2d.drawEllipse(x, y, 24, 12, shadow)
graphics2d.draw(buddy.texture, x, y, buddy.sprite)]]

function ModelAtlas:load()
    self.model = assert(assets.loadAsync('animation-3d/buddy.glb', 'model3d', {owner = self}):await())
    self.tree = assets.texture('sprites/images/tree.png', {filter = 'nearest'})
end

function ModelAtlas:enter()
    self.count = 16
    self.angle = 35
    self.marching = false
    self.shadows = true
    self.paused = false
    self.showsPage = true
    self.time = 0
    self.drawn = {}
    self:build()
    self:frame({
        view = {ModelAtlas.width, ModelAtlas.height},
        code = self:describe(),
        hint = 'The buddies are models of 3D that turn and swing their arms, and the board draws each one as a sprite, so they walk their laps in front of the tree in the middle and behind it. The atlas on the right holds one cell for each model. With their shadows on, the arms and the head of a buddy darken its own body, and its cell keeps more room around it. In the march, fifty sprites show the one cell of one model.',
        controls = {
            ui.formField{label = 'Buddies that walk', ui.stepper{id = 'count', items = ModelAtlas.counts, selected = '16', loop = true, onChange = function(event) self:change('count', tonumber(event.selected)) end}},
            ui.formField{label = 'Angle of the camera over the ground', ui.stepper{id = 'angle', items = ModelAtlas.angles, selected = '35', loop = true, onChange = function(event) self:change('angle', tonumber(event.selected)) end}},
            ui.toggle{id = 'march', text = 'March: fifty sprites of one cell', checked = false, onChange = function(event) self:change('marching', event.checked) end},
            ui.toggle{id = 'shadows', text = 'Shadows of the models on themselves', checked = true, onChange = function(event) self:change('shadows', event.checked) end},
            ui.toggle{id = 'paused', text = 'Hold the models still', checked = false, onChange = function(event) self:hold(event.checked) end},
            ui.toggle{id = 'page', text = 'Show the cells of the atlas', checked = true, onChange = function(event) self.showsPage = event.checked end},
        },
    })
end

function ModelAtlas:change(name, value)
    self[name] = value
    self:build()
    self:setCode(self:describe())
end

function ModelAtlas:describe()
    return string.format(ModelAtlas.source, ModelAtlas.unitsPerMeter, self.angle, tostring(self.shadows))
end

function ModelAtlas:hold(paused)
    self.paused = paused
    self.atlas.paused = paused
end

-- One atlas looks from one angle and has its shadows from its start, so another choice takes another atlas. The walkers share out the lanes, evenly spaced in each one, and every walker starts its clip at another moment.
function ModelAtlas:build()
    if self.atlas then
        self.atlas:destroy()
    end
    self.atlas = graphics3d.newModelAtlas({unitsPerMeter = ModelAtlas.unitsPerMeter, pitch = math.rad(self.angle), shadows = self.shadows, owner = self})
    self.atlas.paused = self.paused
    self.walkers = {}
    self.time = 0
    if self.marching then
        self.walkers[1] = self:addWalker(0)
        self.walkers[1].model.node.rotation = m.fromAxisAngle(m.up(), m.halfPi)
        return
    end
    local track = ModelAtlas.track
    for index = 1, self.count do
        local lane = (index - 1) % track.lanes
        local place = (index - 1) // track.lanes
        local mates = (self.count - lane - 1) // track.lanes + 1
        local walker = self:addWalker((index * 0.37) % 1)
        walker.radius = track.first + lane * track.width
        walker.start = (place / mates + lane * 0.13) * m.tau
        walker.pace = track.speed / (walker.radius * (1 + track.stretch) / 2)
        self.walkers[index] = walker
    end
    self:walk()
end

function ModelAtlas:addWalker(start)
    local model = self.atlas:addModel(self.model)
    local animator = animation3d.animator(model.node:component('animator3d'))
    animator.clip = 'walk'
    animator.time = start
    return {model = model}
end

function ModelAtlas:update(dt)
    ModelAtlas.super.update(self, dt)
    if not self.paused then
        self.time = self.time + dt
        self:walk()
    end
    local sprites = self.marching and ModelAtlas.files * ModelAtlas.rows or self.count
    self:status(string.format('%d %s of 3D in %d %s, drawn by %d sprites', self.atlas.modelCount, self.atlas.modelCount == 1 and 'model' or 'models', self.atlas.pageCount, self.atlas.pageCount == 1 and 'page' or 'pages', sprites))
end

-- Puts every buddy where the time of the walk takes it on its lane, so its place never depends on the frames before, and turns it along the lane.
function ModelAtlas:walk()
    if self.marching then
        return
    end
    local stretch = ModelAtlas.track.stretch
    for _, walker in ipairs(self.walkers) do
        local angle = walker.start - self.time * walker.pace
        walker.x, walker.z = math.cos(angle) * walker.radius * stretch, math.sin(angle) * walker.radius
        walker.model.node.rotation = m.fromAxisAngle(m.up(), math.atan(math.sin(angle) * stretch, -math.cos(angle)))
    end
end

-- The point of the board of a point of the ground, which the angle of the atlas flattens as it does the models.
function ModelAtlas:place(x, z)
    return ModelAtlas.middle + x * ModelAtlas.unitsPerMeter, z * ModelAtlas.unitsPerMeter * math.sin(math.rad(self.angle)) + 40
end

-- What stands on the ground draws from the back to the front by the point where it stands.
function ModelAtlas:collect()
    local drawn = self.drawn
    for index = #drawn, 1, -1 do
        drawn[index] = nil
    end
    for _, tree in ipairs(ModelAtlas.trees) do
        local x, y = self:place(tree[1], tree[2])
        drawn[#drawn + 1] = {x = x, y = y, height = tree[3]}
    end
    if self.marching then
        self:collectMarch(drawn)
    else
        for _, walker in ipairs(self.walkers) do
            local x, y = self:place(walker.x, walker.z)
            drawn[#drawn + 1] = {x = x, y = y, model = walker.model}
        end
    end
    table.sort(drawn, function(first, second)
        if first.y ~= second.y then
            return first.y < second.y
        end
        return first.x < second.x
    end)
    return drawn
end

-- The march walks across the whole view from the left to the right, and a file that left it comes back at its other side.
function ModelAtlas:collectMarch(drawn)
    local bounds = graphics2d.canvasBounds()
    local length = bounds.width * ModelAtlas.files / (ModelAtlas.files - 1)
    for row = 1, ModelAtlas.rows do
        for file = 1, ModelAtlas.files do
            local along = (file / ModelAtlas.files * length + self.time * ModelAtlas.marchSpeed * ModelAtlas.unitsPerMeter) % length
            local _, y = self:place(0, (row - (ModelAtlas.rows + 1) * 0.5) * ModelAtlas.gap)
            drawn[#drawn + 1] = {x = bounds.x + along - (length - bounds.width) * 0.5, y = y + 1, model = self.walkers[1].model}
        end
    end
end

function ModelAtlas:draw()
    self:drawGround()
    local flat = math.sin(math.rad(self.angle))
    local drawn = self:collect()
    for _, item in ipairs(drawn) do
        local radius = item.model and 25 or 38
        graphics2d.drawEllipse(item.x, item.y, radius, radius * flat, ModelAtlas.shadow)
    end
    for _, item in ipairs(drawn) do
        if item.model then
            graphics2d.draw(item.model.texture, item.x, item.y, item.model.sprite)
        else
            graphics2d.draw(self.tree, item.x, item.y, {width = item.height * 2 / 3, height = item.height, pivotX = 0.5, pivotY = 0.94})
        end
    end
    if self.showsPage then
        self:drawCells()
    end
end

function ModelAtlas:drawGround()
    graphics2d.drawRect(graphics2d.canvasBounds(), ModelAtlas.grass, {layer = -900})
    local flat = math.sin(math.rad(self.angle))
    local x, y = self:place(0, 0)
    graphics2d.drawEllipse(x, y, 480, 420 * flat, ModelAtlas.lightGrass)
    if not self.marching then
        self:drawTrack()
    end
    for _, tuft in ipairs(ModelAtlas.tufts) do
        local tuftX, tuftY = self:place(tuft[1], tuft[2])
        graphics2d.drawEllipse(tuftX, tuftY, 9, 5, '#FF5E9549')
        graphics2d.drawEllipse(tuftX + 10, tuftY + 3, 6, 4, '#FF5E9549')
    end
end

-- An ellipse of the track, whose radius is that of its depth.
function ModelAtlas:drawRing(radius, color)
    local x, y = self:place(0, 0)
    local depth = radius * ModelAtlas.unitsPerMeter
    graphics2d.drawEllipse(x, y, depth * ModelAtlas.track.stretch, depth * math.sin(math.rad(self.angle)), color)
end

-- The clay with a chalk line at each side of every lane, from the outer lane to the grass inside, and the checkered finish line at the front with the numbers of the lanes behind it.
function ModelAtlas:drawTrack()
    local track = ModelAtlas.track
    local inner = track.first - track.width / 2
    for lane = track.lanes, 1, -1 do
        local outer = inner + lane * track.width
        self:drawRing(outer + track.line / 2, ModelAtlas.chalk)
        self:drawRing(outer - track.line / 2, ModelAtlas.clay)
    end
    self:drawRing(inner + track.line / 2, ModelAtlas.chalk)
    self:drawRing(inner - track.line / 2, ModelAtlas.lightGrass)

    local cells = math.floor(track.lanes * track.width / track.finish)
    for row = 0, cells - 1 do
        for column = 0, 1 do
            local left, top = self:place(column * track.finish, inner + row * track.finish)
            local right, bottom = self:place((column + 1) * track.finish, inner + (row + 1) * track.finish)
            graphics2d.drawRect({left, top, right - left, bottom - top}, (row + column) % 2 == 0 and ModelAtlas.chalk or '#FF2A2433')
        end
    end
    for lane = 1, track.lanes do
        local x, y = self:place(-0.35, inner + (lane - 0.5) * track.width)
        Test.caption(tostring(lane), x, y, {size = 20, color = ModelAtlas.chalk, anchor = {0.5, 0.5}, wrap = false, layer = 0})
    end
end

-- The card beside the board with the cells that the page of the atlas holds, one for each model, as large as they fit.
function ModelAtlas:drawCells()
    local bounds = graphics2d.canvasBounds()
    local left, top = ModelAtlas.cardAt, -ModelAtlas.height * 0.5
    graphics2d.drawRect({left, bounds.y, bounds.x + bounds.width - left, bounds.height}, '#FF181D26', {layer = 1})
    Test.caption('Cells of the atlas', left + 14, top + 12, {size = 20, color = Test.ink, wrap = false})

    local count = #self.walkers
    local columns = count == 1 and 1 or count <= 6 and 2 or 4
    local rows = math.ceil(count / columns)
    local width = (ModelAtlas.width * 0.5 - left - 28) / columns
    local height = math.min((ModelAtlas.height - 64) / rows, width * 1.4)
    for index, walker in ipairs(self.walkers) do
        local x = left + 14 + (index - 1) % columns * width
        local y = top + 50 + (index - 1) // columns * height
        graphics2d.drawShape({x + 2, y + 2, width - 4, height - 4}, {radius = 6, color = '#FF2C3444', layer = 2})
        self:drawCell(walker.model, x + width * 0.5, y + height * 0.5, width - 6, height - 6)
    end
end

-- The part of the page that holds a model, whole inside a box around a point.
function ModelAtlas:drawCell(model, x, y, width, height)
    local sprite = model.sprite
    local scale = math.min(width / sprite.width, height / sprite.height)
    graphics2d.draw(model.texture, x, y, {source = sprite.source, width = sprite.width * scale, height = sprite.height * scale, pivotX = 0.5, pivotY = 0.5, blend = sprite.blend, layer = 3})
end

return ModelAtlas
