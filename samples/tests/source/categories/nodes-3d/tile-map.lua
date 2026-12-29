-- A 3D tile map: a marble run of three tiles, a block of wood, a ramp and a block of rubber, that snap into the cells of a grid. The run builds itself, ramp after ramp, and a ball rolls down what stands and comes back from the rubber, since each tile brings its collider with its friction and its bounce. The person puts a tile against any other one, in any of its 24 orientations, or takes one out, and the ball meets the change at once. A second map of one cell on a pedestal shows the next tile the way it will stand.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local terrain3d = require('haylen.terrain3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local TileMap = haylen.class('TileMap3DTest', Stage3D)

TileMap.yaw = math.rad(-22)
TileMap.pitch = math.rad(24)
TileMap.bounds = m.box3d({-4.5, 0, -1.5}, {4.5, 4.9, 4.2})

-- Where the corner of the first cell of the map stands, and the cells that a person builds in.
TileMap.corner = m.vec3(-3.5, 0, -1.5)
TileMap.least = m.vec3(-1, 0, -1)
TileMap.most = m.vec3(7, 5, 4)

-- The steps of the run: the moment in seconds, the cell, the tile, its quarter turns and the side that its top points at.
TileMap.steps = {
    {at = 0.8, cell = m.vec3(1, 3, 1), tile = 'ramp', turns = 0, up = 'up'},
    {at = 1.3, cell = m.vec3(2, 2, 1), tile = 'ramp', turns = 0, up = 'up'},
    {at = 1.8, cell = m.vec3(3, 1, 1), tile = 'ramp', turns = 0, up = 'up'},
    {at = 2.3, cell = m.vec3(7, 1, 1), tile = 'rubber', turns = 0, up = 'up'},
}

-- When the ramps are checked and the ball starts, how long it may take to the rubber and how often it starts again, in seconds.
TileMap.checkAt = 2.8
TileMap.launchAt = 3.2
TileMap.longestRun = 6
TileMap.interval = 9

-- The ball in the space of the map, in meters and meters per second.
TileMap.ball = {radius = 0.3, start = m.vec3(-0.5, 4.32, 1.5), velocity = m.vec3(1.6, 0, 0)}

-- The pedestal of the next tile, in the world.
TileMap.pedestal = {at = m.vec3(-3.4, 0, 3.4), size = m.vec3(1.4, 0.3, 1.4)}

TileMap.tiles = {{id = 'block', text = 'Block'}, {id = 'ramp', text = 'Ramp'}, {id = 'rubber', text = 'Rubber'}, {id = 'nothing', text = 'Nothing, take it out'}}
TileMap.sides = {{id = 'up', text = 'Up'}, {id = 'down', text = 'Down'}, {id = 'left', text = 'Left'}, {id = 'right', text = 'Right'}, {id = 'back', text = 'Back'}, {id = 'forward', text = 'Forward'}}

function TileMap:enter()
    self.results = Results(self.entry.code)
    self.tile, self.turns, self.side = 'ramp', 0, 'up'

    local place = self:nodesWorld()
    self.physics = physics3d.world(place, {interpolate = true})
    self.physics:addBody({type = 'static', shape = physics3d.newBox({40, 1, 40}), position = {0, -0.5, 0}})
    self.tree = nodes3d.tree(place)
    self.tileset = self:makeTileset()

    self:look({bounds = TileMap.bounds})
    self:ground()
    self.level = self.tree:add({name = 'level', position = TileMap.corner}):addComponent('tileMap3d')
    self.map = terrain3d.newTileMap({tileset = self.tileset})
    terrain3d.setTileMap(self.level, self.map)
    self:buildPedestal()
    self:buildBall()
    self:legend({{'wood', 'Block'}, {'body', 'Ramp'}, {'accent', 'Rubber'}, {'good', 'Ball'}})
    self:startAgain()
    self:checkBake()

    self:frame({
        hint = 'Every piece is a tile in a cell of the grid. Pick a tile, its quarter turns and the side its top points at, which the pedestal shows, and build: put a block in the way of the ball or take a ramp out while it rolls.',
        act = 'Put the tile against another one, or take one out,',
        code = self:source(),
        controls = {
            ui.formField{label = 'Tile', ui.stepper{id = 'tile', items = TileMap.tiles, selected = self.tile, wrap = true, onChange = function(event) self:choose('tile', event.selected) end}},
            ui.formField{label = 'Quarter turns', ui.stepper{id = 'turns', value = self.turns, min = 0, max = 3, wrap = true, onChange = function(event) self:choose('turns', event.value) end}},
            ui.formField{label = 'Its top points', ui.stepper{id = 'side', items = TileMap.sides, selected = self.side, wrap = true, onChange = function(event) self:choose('side', event.selected) end}},
            ui.toggle{id = 'joined', text = 'Draw the map joined into one mesh', checked = false, onChange = function(event) self:setJoined(event.checked) end},
            ui.button{id = 'launch', text = 'Start the ball', onClick = function() self:startBall() end},
            ui.button{id = 'again', text = 'Build the run again', onClick = function() self:startAgain() end},
        },
    })
end

-- The nodes and their bodies end with the test, before the worlds that hold them.
function TileMap:exit()
    self.tree:clear()
    TileMap.super.exit(self)
end

-- The library of the map. The ramp goes down along `x`, from the top of its cell to the floor, and collides as its hull, while the blocks collide as boxes. The rubber gives the ball most of its speed back.
function TileMap:makeTileset()
    local cube = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.05, segments = 3}), {keepData = true})
    local bevel = 0.03
    local profile = {m.vec2(0, 0), m.vec2(1, 0), m.vec2(0, 1)}
    local wedge = graphics3d.newMesh(graphics3d.primitives.extrude({profile}, {depth = 1 - bevel * 2, bevelThickness = bevel, bevelSize = bevel}), {keepData = true})
    local middle = m.compose({0, 0.5, 0})
    return terrain3d.newTileset({
        {name = 'block', mesh = cube, materials = {self:material('wood')}, transform = middle, collider = 'box', friction = 0.8},
        {name = 'ramp', mesh = wedge, materials = {self:material('body')}, transform = m.compose({-0.5, 0, bevel - 0.5}), collider = 'hull', friction = 0.8},
        {name = 'rubber', mesh = cube, materials = {self:material('accent')}, transform = middle, collider = 'box', friction = 0.8, restitution = 0.85},
    })
end

-- The next tile stands in a map of its own, which collides with nothing.
function TileMap:buildPedestal()
    local pedestal = TileMap.pedestal
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = pedestal.size, radius = 0.06, segments = 3}))
    self:renderWorld():add({mesh = mesh, materials = {self:material('scenery')}, transform = m.compose(pedestal.at + m.vec3(0, pedestal.size.y / 2, 0))})
    self.nextMap = terrain3d.newTileMap({tileset = self.tileset})
    local node = self.tree:add({name = 'next', position = pedestal.at + m.vec3(-0.5, pedestal.size.y, -0.5)})
    terrain3d.setTileMap(node:addComponent('tileMap3d', {collider = false}), self.nextMap)
    local half = pedestal.size.x / 2
    self.nextLabel = self:label({text = '', at = pedestal.at + m.vec3(0, 0.6, 0), box = m.box3d({-half, -0.6, -half}, {half, 0.8, half}), side = 'right'})
    self:showNext()
end

-- The ball wears a belt, so its roll can be seen.
function TileMap:buildBall()
    local ball = TileMap.ball
    self.body = self.physics:addBody({shape = physics3d.newSphere(ball.radius), position = TileMap.corner + ball.start, friction = 0.8, restitutionCombine = 'maximum', motionQuality = 'linearCast', enabled = false})
    local world = self:renderWorld()
    local belt = graphics3d.newMesh(graphics3d.primitives.torus({radius = ball.radius - 0.01, tube = 0.03}))
    self.ballParts = {
        world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = ball.radius})), materials = {self:material('good')}}),
        world:add({mesh = belt, materials = {self:material('stone')}}),
    }
end

-- Lays the wood out and lets the ramps and the rubber follow one by one.
function TileMap:startAgain()
    self:setJoined(false)
    local map = self.map
    map:clear()
    map:fill({0, 0, 0}, {7, 0, 2}, 'block')
    map:fill({0, 1, 1}, {0, 3, 1}, 'block')
    map:fill({1, 1, 1}, {1, 2, 1}, 'block')
    map:setTile({2, 1, 1}, 'block')

    -- A ramp on each side holds the tower up, and one that stands on its head holds the balcony where the ball starts.
    map:setTile({0, 1, 0}, 'ramp', 1)
    map:setTile({0, 1, 2}, 'ramp', 3)
    map:setTile({-1, 3, 1}, 'block')
    map:setTile({-1, 2, 1}, 'ramp', 2, 'down')

    self.clock, self.step = 0, 0
    self.sloped, self.launched, self.arrived, self.edited = false, nil, false, false
    self.body.enabled = false
    self.body.position = TileMap.corner + TileMap.ball.start
    self.results:set('slopes', 'waiting', 'The ramps collide the way they stand', 'The run builds itself.')
    self.results:set('run', 'waiting', 'The ball rolls down the tiles to the rubber', 'The ball waits for the run.')
end

-- The map of the wood alone joins into one mesh with the two materials that it uses.
function TileMap:checkBake()
    local pieces = self.map:bake()
    local ok = #pieces == 1 and #pieces[1].materials == 2
    self.results:set('bake', ok and 'pass' or 'fail', 'The map joins into one mesh', string.format('%d tiles made %d mesh with %d materials.', self.map.tileCount, #pieces, #pieces[1].materials))
end

function TileMap:choose(key, value)
    self[key] = value
    self:showNext()
    self:setCode(self:source())
end

function TileMap:showNext()
    if self.tile == 'nothing' then
        self.nextMap:clear()
        Stage3D.setLabel(self.nextLabel, '[b]Next tap[/b]\nTakes a tile out')
        return
    end
    self.nextMap:setTile({0, 0, 0}, self.tile, self.turns, self.side)
    Stage3D.setLabel(self.nextLabel, string.format("[b]Next tile[/b]\n'%s', %d, '%s'", self.tile, self.turns, self.side))
end

-- The cell of a tap: the one of the tile for taking it out, the empty one at the side that the person sees for putting a tile there, or the one over the ground.
function TileMap:cellOf(ray)
    local hit = self.map:raycast(ray)
    if self.tile == 'nothing' then
        return hit and hit.cell
    end
    if hit then
        return hit.neighbor
    end
    local ground = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    return ground and self.map:cellAt(ground.point + m.vec3(0, 0.01, 0))
end

function TileMap:act(ray)
    local cell = self:cellOf(ray)
    if not cell then
        return
    end
    local least, most = TileMap.least, TileMap.most
    if cell.x < least.x or cell.y < least.y or cell.z < least.z or cell.x > most.x or cell.y > most.y or cell.z > most.z then
        self:log('The cell (%d, %d, %d) lies outside the stage.', cell.x, cell.y, cell.z)
        return
    end

    self:setJoined(false)
    self.edited = true
    if self.tile == 'nothing' then
        self.map:setTile(cell, nil)
    else
        self.map:setTile(cell, self.tile, self.turns, self.side)
    end
end

-- Draws the map as the one mesh that its tiles join into, below the node of the map, while the tiles hide and go on colliding. A change of the map draws the tiles again.
function TileMap:setJoined(value)
    if value == (self.joined ~= nil) then
        return
    end
    if value then
        local piece = self.map:bake()[1]
        if not piece then
            self:set('joined', {checked = false})
            return
        end
        self.joined = self.level.node:add({name = 'joined'})
        graphics3d.setMesh(self.joined:addComponent('mesh3d'), graphics3d.newMesh(piece.mesh), piece.materials)
    else
        self.joined:destroy()
        self.joined = nil
        self:set('joined', {checked = false})
    end
    self.level:set('visible', not value)
end

-- The button starts the ball again once the run stands, since a ball that starts before it falls past the ramps.
function TileMap:startBall()
    if not self.launched then
        self:log('The ball waits until the run stands.')
        return
    end
    self:launchBall()
end

function TileMap:launchBall()
    local ball, body = TileMap.ball, self.body
    body.enabled = true
    body.position = TileMap.corner + ball.start
    body.angularVelocity = m.vec3(0, 0, 0)
    body.linearVelocity = ball.velocity
    self.launched = self.clock
end

-- A ray from above meets each ramp in the middle of its slope, whose normal leans the way it goes down.
function TileMap:checkSlopes()
    self.sloped = true
    local right = 0
    for index = 1, 3 do
        local center = self.map:centerOf(TileMap.steps[index].cell)
        local hit = self.physics:raycast(m.ray3d(center + m.vec3(0, 3, 0), m.vec3(0, -1, 0), 5))
        if hit and math.abs(hit.point.y - center.y) < 0.05 and hit.normal.x > 0.65 and hit.normal.y > 0.65 then
            right = right + 1
        end
    end
    self.results:set('slopes', right == 3 and 'pass' or 'fail', 'The ramps collide the way they stand', string.format('Rays from above met %d of 3 slopes at half their height, leaning along x.', right))
end

function TileMap:checkRun()
    if self.arrived or not self.launched then
        return
    end
    local x = self.body.position.x - TileMap.corner.x
    if self.edited then
        self.arrived = true
        self.results:set('run', 'info', 'The ball rolls down the tiles to the rubber', 'You changed the run, so the ball goes where your tiles lead it.')
    elseif x > 7 - TileMap.ball.radius - 0.1 then
        self.arrived = true
        self.results:set('run', 'pass', 'The ball rolls down the tiles to the rubber', string.format('It met the rubber %.1f seconds after its start.', self.clock - self.launched))
    elseif self.clock - self.launched > TileMap.longestRun then
        self.arrived = true
        self.results:set('run', 'fail', 'The ball rolls down the tiles to the rubber', string.format('It came to %.1f of 7 meters.', x))
    end
end

-- Puts the tiles of the run whose moment came, then checks the ramps and starts the ball, again and again.
function TileMap:build(dt)
    self.clock = self.clock + dt
    while self.step < #TileMap.steps and self.clock >= TileMap.steps[self.step + 1].at do
        self.step = self.step + 1
        local step = TileMap.steps[self.step]
        self:setJoined(false)
        self.map:setTile(step.cell, step.tile, step.turns, step.up)
    end
    if not self.sloped and self.clock >= TileMap.checkAt then
        if self.edited then
            self.sloped = true
            self.results:set('slopes', 'info', 'The ramps collide the way they stand', 'You changed the run before the check.')
        else
            self:checkSlopes()
        end
    end
    if self.clock >= TileMap.launchAt and (not self.launched or self.clock - self.launched >= TileMap.interval) then
        self:launchBall()
    end
end

-- The bodies move in the fixed steps of the scene.
function TileMap:fixedUpdate(step)
    self.physics:step(step)
end

function TileMap:hasPendingSteps()
    return not self.sloped or not self.arrived
end

function TileMap:update(dt)
    TileMap.super.update(self, dt)
    self:build(dt)
    self:checkRun()

    local position, rotation = self.body:renderTransform()
    local place = m.compose(position, rotation)
    for _, part in ipairs(self.ballParts) do
        part.transform = place
    end
    local drawn = self.joined and '1 mesh joined from them' or 'one instanced draw for each kind'
    self:status(string.format('%d tiles, drawn as %s. The ball rolls at %.1f m/s.', self.map.tileCount, drawn, self.body.linearVelocity:length()))
end

function TileMap:source()
    local put = self.tile == 'nothing' and 'map:setTile(hit.cell, nil)' or string.format("map:setTile(hit.neighbor, '%s', %d, '%s')", self.tile, self.turns, self.side)
    return table.concat({
        "local kit = terrain3d.newTileset({{name = 'rubber', mesh = cube, materials = {yellow}, collider = 'box', restitution = 0.85}, ...})",
        'local map = terrain3d.newTileMap({tileset = kit})',
        "terrain3d.setTileMap(node:addComponent('tileMap3d'), map)",
        "map:fill({0, 0, 0}, {7, 0, 2}, 'block')",
        'local hit = map:raycast(ray)',
        put,
    }, '\n')
end

return TileMap
