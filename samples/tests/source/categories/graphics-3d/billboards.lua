-- Billboards and text: two boxers of an animated sheet spar on the plinth under a sign, with their names over them, and a drum whose words run around it. The person picks how the boxers face the camera and how the names keep their size, lets the lights of the stage reach the boxers and shows the names through whatever stands in front of them, while the orbit of the stage shows from every side what turns and what stays.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Billboards = haylen.class('Billboards', Stage3D)

Billboards.bounds = m.box3d({-2.1, 0, -1.2}, {2.1, 2.7, 1.5})
Billboards.yaw = math.rad(-14)
Billboards.pitch = math.rad(12)

Billboards.facings = {{id = 'cylindrical', text = 'Cylindrical'}, {id = 'spherical', text = 'Spherical'}, {id = 'none', text = 'None'}}
Billboards.sizes = {{id = 'screen', text = 'On the screen'}, {id = 'world', text = 'In the world'}}

-- The boxers stand with their feet at these places and look at each other, and 290 pixels of their sheet make a meter, so they stand 1.4 meters tall.
Billboards.boxers = {{name = 'Ada', x = -1.15, start = 0}, {name = 'Bo', x = 1.15, start = 0.28, flip = true}}
Billboards.pixelsPerMeter = 290
Billboards.nameHeight = 1.62

-- The drum stands in front of the boxers, and its words run around its middle.
Billboards.drum = {center = m.vec3(0, 0.3, 0.95), radius = 0.42, height = 0.6}
Billboards.drumSpeed = 0.12

Billboards.code = [[
local punch = assets.load('animation-2d/fighter.json', 'spriteAtlas2d', {filter = 'linear', mipmaps = true}):animation('punch')
local boxer = world:addSprite({texture = punch.texture, frame = punch:frameData(1), pixelsPerMeter = 290, billboard = 'cylindrical'})
boxer.frame = punch:frameData(punch:frameAt(time))  -- The next frame of the sheet.
local name = world:addText({text = 'Ada', style = {size = 22, outlineWidth = 3}, billboard = 'spherical', screenSize = true, transform = m.compose({-1.15, 1.62, 0})})
local rim = graphics3d.newTextPath(m.spline3d(circle, {closed = true}))
local words = world:addText({text = 'Round one', style = {size = 24}, path = rim})
rim.offset = time * 0.12
words.path = rim  -- The words run around the drum.]]

Billboards.sheet = {filter = 'linear', mipmaps = true}

assets.defineGroups({groups = {billboards = {{path = 'animation-2d/fighter.json', type = 'spriteAtlas2d', options = Billboards.sheet}}}})

function Billboards:load(context)
    context:preloadAsync('billboards'):await()
end

function Billboards:unload()
    assets.unloadGroup('billboards')
end

function Billboards:enter()
    self.time = 0
    self.facing = 'cylindrical'
    self.nameSize = 'screen'
    self:look({bounds = Billboards.bounds, yaw = Billboards.yaw, pitch = Billboards.pitch})
    self:ground()
    self.world = self:renderWorld()
    self:buildSign()
    self:buildDrum()
    self:buildBoxers()
    self:check()

    self:frame({
        hint = 'Cylindrical boxers turn around their own up axis, spherical ones face the camera from above too, and boxers without a mode stay flat as a poster. Names of the screen keep their size at any distance.',
        code = Billboards.code,
        controls = {
            ui.formField{label = 'Boxers face the camera', ui.stepper{id = 'facing', items = Billboards.facings, selected = 'cylindrical', wrap = true, onChange = function(event) self:face(event.value) end}},
            ui.formField{label = 'Names keep their size', ui.stepper{id = 'size', items = Billboards.sizes, selected = 'screen', wrap = true, onChange = function(event) self:sizeNames(event.value) end}},
            ui.toggle{id = 'lit', text = 'Light the boxers', onChange = function(event) self:light(event.checked) end},
            ui.toggle{id = 'through', text = 'Names show through', onChange = function(event) self:showThrough(event.checked) end},
        },
        focus = 'facing',
    })
end

-- A board on two posts behind the boxers, whose words are a rich text that lies on it as paint does.
function Billboards:buildSign()
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.06, height = 2.3}))
    for _, x in ipairs({-1.35, 1.35}) do
        self.world:add({mesh = post, materials = {self:material('wood')}, transform = m.compose({x, 1.15, -0.95})})
    end
    local board = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(3.1, 0.62, 0.1), radius = 0.04, segments = 4}))
    self.world:add({mesh = board, materials = {self:material('scenery')}, transform = m.compose({0, 2.3, -0.95})})
    self.words = graphics2d.newRichText('[b][gradient=#FFFFE9A8,#FFFFC93C]Harbor[/gradient] boxing[/b]', {size = 40, color = '#FFFFFFFF'})
    self.sign = self.world:addText({richText = self.words, pixelsPerMeter = 110, transform = m.compose({0, 2.3, -0.89})})
end

function Billboards:buildDrum()
    local drum = Billboards.drum
    local wall = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = drum.radius, bottomRadius = drum.radius, height = drum.height, radialSegments = 64}))
    self.world:add({mesh = wall, materials = {self:material('body')}, transform = m.compose(drum.center)})
    local rim = graphics3d.newMesh(graphics3d.primitives.torus({radius = drum.radius, tube = 0.03, radialSegments = 16, tubularSegments = 96}))
    local lying = m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)
    for _, y in ipairs({0.03, drum.height}) do
        self.world:add({mesh = rim, materials = {self:material('accent')}, transform = m.compose({drum.center.x, y, drum.center.z}, lying)})
    end

    -- The circle runs counter-clockwise as seen from above, so its words read from left to right from the outside.
    local circle = {}
    for index = 1, 24 do
        local angle = (index - 1) / 24 * math.pi * 2
        circle[index] = m.vec3(math.sin(angle) * (drum.radius + 0.004), 0, math.cos(angle) * (drum.radius + 0.004))
    end
    self.path = graphics3d.newTextPath(m.spline3d(circle, {closed = true}))
    self.round = self.world:addText({text = 'Round one, ring the bell!', style = {size = 24, color = '#FFFFFFFF'}, path = self.path, pixelsPerMeter = 130, transform = m.compose({drum.center.x, 0.24, drum.center.z})})
end

function Billboards:buildBoxers()
    self.punch = assets.load('animation-2d/fighter.json', 'spriteAtlas2d', Billboards.sheet):animation('punch')
    self.boxers = {}
    for index, boxer in ipairs(Billboards.boxers) do
        local sprite = self.world:addSprite({texture = self.punch.texture, frame = self.punch:frameData(1), flipHorizontal = boxer.flip or false, pixelsPerMeter = Billboards.pixelsPerMeter, billboard = self.facing, transform = m.compose({boxer.x, 0, 0})})
        local name = self.world:addText({text = boxer.name, style = {size = 22, outlineWidth = 3, outlineColor = '#FF241733'}, billboard = 'spherical', screenSize = true, transform = m.compose({boxer.x, Billboards.nameHeight, 0})})
        self.boxers[index] = {sprite = sprite, name = name, start = boxer.start, frame = 1}
    end
end

-- The sizes that the world gives its sprites and texts follow from their pixels, and the frames of the sheet stand on the pivot of their slice.
function Billboards:check()
    self.results = self.results or Results(self.entry.code)
    local height = self.boxers[1].sprite.worldSize.y
    local expected = self.punch:frameData(1).originalSize.y / Billboards.pixelsPerMeter
    self.results:set('spriteSize', m.approximately(height, expected) and 'pass' or 'fail', 'Pixels become meters', string.format('A boxer stands %.2f meters tall, and its frame asks for %.2f.', height, expected))
    local length = self.round.worldSize.x
    self.results:set('pathLength', length < self.path.length and 'pass' or 'fail', 'The words fit around the drum', string.format('The words take %.2f of %.2f meters.', length, self.path.length))
end

function Billboards:face(mode)
    self.facing = mode
    for _, boxer in ipairs(self.boxers) do
        boxer.sprite.billboard = mode
    end
end

-- A name of the screen takes its size in points, and one of the world takes 90 pixels for each meter.
function Billboards:sizeNames(size)
    self.nameSize = size
    for _, boxer in ipairs(self.boxers) do
        boxer.name.pixelsPerMeter = 90
        boxer.name.screenSize = size == 'screen'
    end
end

function Billboards:light(lit)
    for _, boxer in ipairs(self.boxers) do
        boxer.sprite.lit = lit
    end
end

function Billboards:showThrough(through)
    for _, boxer in ipairs(self.boxers) do
        boxer.name.depthTest = not through
    end
end

function Billboards:update(dt)
    Billboards.super.update(self, dt)
    self.time = self.time + dt
    for _, boxer in ipairs(self.boxers) do
        local frame = self.punch:frameAt(self.time + boxer.start)
        if frame ~= boxer.frame then
            boxer.frame = frame
            boxer.sprite.frame = self.punch:frameData(frame)
        end
    end
    self.path.offset = self.time * Billboards.drumSpeed
    self.round.path = self.path

    local facing = self.facing == 'none' and 'stay as they stand' or self.facing == 'spherical' and 'face the camera from every side' or 'turn around their up axis'
    self:status(string.format('The boxers %s, and their names keep their size %s', facing, self.nameSize == 'screen' and 'on the screen' or 'in the world'))
end

return Billboards
