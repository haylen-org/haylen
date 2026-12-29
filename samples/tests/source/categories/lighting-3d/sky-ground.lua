-- A panorama on the ground: a crate, a mirror ball and a pot stand on the pavement of a round court that is only a picture. The test builds the court in a world of its own, captures it once from the height of a person into the six faces of a sky, and shows that sky behind the three objects. On the ground, the pavement of the picture passes under the camera and the columns stand around the court. Without a ground the picture is far away, so it turns with the camera and the objects slide over it. The person switches the ground, sets the height that the picture was seen from and how far its ground reaches, and turns and moves the camera around the objects.
local async = require('async')
local collections = require('haylen.collections')
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local SkyGround = haylen.class('SkyGround', Stage3D)

SkyGround.yaw = math.rad(-18)
SkyGround.pitch = math.rad(12)
SkyGround.bounds = m.box3d({-1.65, 0, -0.5}, {1.65, 0.95, 0.5})

-- The court: how high the camera that captures it stands, how far its pavement of tiles reaches, and the columns that stand around it, which the dome of the ground meets.
SkyGround.eyeHeight = 1.6
SkyGround.columnsAt = 17
SkyGround.columns = 24
SkyGround.wallAt = 20
SkyGround.columnHeight = 4.2
SkyGround.tiles = {'#FFCDBFA6', '#FF9C8A72'}

SkyGround.reaches = {{id = '6', text = '6 m'}, {id = '17', text = '17 m, the columns'}, {id = '60', text = '60 m'}}

function SkyGround:enter()
    self:look({bounds = SkyGround.bounds, yaw = SkyGround.yaw, pitch = SkyGround.pitch})
    self.world = self:renderWorld()
    local rig = self:rig()
    rig.sky.visible = false
    rig.sun.shadowCascades = 2
    rig.sun.shadowDistance = 14
    self.sky = lighting3d.newEnvironment({resolution = 1024})
    self.lies, self.height, self.reach = true, SkyGround.eyeHeight, SkyGround.columnsAt
    self:lay()
    self:buildObjects()
    self:buildCourt(rig.sun)
    self:capture()

    -- The faces of the sky live on the GPU alone, so a GPU that was lost needs a new capture of the court.
    events.on('graphicsRestored', function() self:capture() end, {owner = self})
    self:frame({
        hint = 'The court is a picture, and only the three objects are real. Turn and move the camera: on the ground, the pavement passes under it as a real one does. Take the ground away and the picture turns with the camera, so the objects seem to slide over it. A wrong height makes the tiles of the picture too large or too small.',
        controls = {
            ui.toggle{id = 'lies', text = 'The picture lies on the ground', checked = true, onChange = function(event) self:lay({lies = event.checked}) end},
            ui.formField{label = 'Height the picture was seen from in meters', ui.slider{id = 'height', min = 0.6, max = 4, step = 0.1, decimals = 1, value = self.height, showValue = true, onChange = function(event) self:lay({height = event.value}) end}},
            ui.formField{label = 'Reach of the ground', ui.stepper{id = 'reach', items = SkyGround.reaches, selected = '17', onChange = function(event) self:lay({reach = tonumber(event.selected)}) end}},
        },
        focus = 'lies',
    })
end

-- Lays the picture on the ground as the controls set it, or takes it far away.
function SkyGround:lay(change)
    for key, value in pairs(change or {}) do
        self[key] = value
    end
    self.sky.background = {ground = self.lies and {radius = self.reach, height = self.height} or nil}
    self:setCode(self:source())
end

-- The three objects, over a plane that shows nothing but their shadows.
function SkyGround:buildObjects()
    local primitives = graphics3d.primitives
    local shadow = graphics3d.newMaterial({model = 'shadowOnly', alphaMode = 'blend', baseColor = m.color(0, 0, 0, 0.6)})
    self.world:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(12, 12)})), materials = {shadow}, castsShadows = false})

    local crate = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.8, 0.8, 0.8), radius = 0.04, segments = 4}))
    self.world:add({mesh = crate, materials = {graphics3d.newMaterial({baseColor = '#FFB9854E', roughness = 0.8})}, transform = m.compose(m.vec3(-1.2, 0.4, 0), m.fromAxisAngle(m.up(), math.rad(20)))})

    local radius = 0.45
    local ball = graphics3d.newMesh(primitives.sphere({radius = radius, widthSegments = 96, heightSegments = 48}))
    self.world:add({mesh = ball, materials = {graphics3d.newMaterial({baseColor = '#FFF2F2F2', metallic = 1, roughness = 0.03})}, transform = m.compose(m.vec3(0, radius, 0))})

    local outline = {m.vec2(0, 0), m.vec2(0.24, 0), m.vec2(0.27, 0.03), m.vec2(0.38, 0.5), m.vec2(0.4, 0.62), m.vec2(0.45, 0.64), m.vec2(0.45, 0.76), m.vec2(0.39, 0.76), m.vec2(0.36, 0.6), m.vec2(0, 0.58)}
    local pot = graphics3d.newMesh(primitives.lathe(outline, {segments = 64}))
    self.world:add({mesh = pot, materials = {graphics3d.newMaterial({baseColor = '#FFC4623E', roughness = 0.75})}, transform = m.compose(m.vec3(1.15, 0, 0))})
end

-- Adds many copies of a mesh in one draw, each at a place with a turn around the up axis.
function SkyGround.addCopies(world, mesh, color, places)
    local copies = collections.newFloatBuffer(#places * 16)
    for index, place in ipairs(places) do
        local first = (index - 1) * 16
        local across, along = math.cos(place.turn or 0), math.sin(place.turn or 0)
        copies[first + 1], copies[first + 3] = across, -along
        copies[first + 6] = 1
        copies[first + 9], copies[first + 11] = along, across
        copies[first + 13], copies[first + 14], copies[first + 15], copies[first + 16] = place.x, place.y, place.z, 1
    end
    world:setBatch(world:add({mesh = mesh, materials = {graphics3d.newMaterial({baseColor = color, roughness = 0.9})}}), copies)
end

-- The court in a world of its own under a clear sky, with the sun of the stage: tiles of 1 meter in two stones, a ring of columns that carry a beam, and a wall behind them.
function SkyGround:buildCourt(sun)
    local primitives = graphics3d.primitives
    local court = graphics3d.renderWorld(nodes.newWorld({owner = self}))
    court.environment = lighting3d.newEnvironment({sky = 'atmosphere', atmosphere = {dimsLights = false}})
    court:addLight({type = 'directional', color = sun.color, intensity = sun.intensity, direction = sun.direction, castsShadows = true, shadowCascades = 4, shadowDistance = 45})

    local stones = {{}, {}}
    for x = -SkyGround.wallAt, SkyGround.wallAt do
        for z = -SkyGround.wallAt, SkyGround.wallAt do
            local kind = stones[(x + z) % 2 + 1]
            kind[#kind + 1] = {x = x, y = -0.05, z = z}
        end
    end
    local tile = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.985, 0.1, 0.985), radius = 0.012, segments = 2}))
    for kind, places in ipairs(stones) do
        SkyGround.addCopies(court, tile, SkyGround.tiles[kind], places)
    end
    court:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(60, 60)})), materials = {graphics3d.newMaterial({baseColor = '#FF5E5344', roughness = 1})}, transform = m.compose(m.vec3(0, -0.03, 0))})

    local height = SkyGround.columnHeight
    local feet, beams = {}, {}
    for index = 1, SkyGround.columns do
        local angle = 2 * math.pi * index / SkyGround.columns
        feet[index] = {x = math.sin(angle) * SkyGround.columnsAt, y = 0, z = math.cos(angle) * SkyGround.columnsAt}
        local between = angle + math.pi / SkyGround.columns
        local away = SkyGround.columnsAt * math.cos(math.pi / SkyGround.columns)
        beams[index] = {x = math.sin(between) * away, y = height + 0.3, z = math.cos(between) * away, turn = between}
    end
    local outline = {m.vec2(0, 0), m.vec2(0.48, 0), m.vec2(0.48, 0.2), m.vec2(0.36, 0.3), m.vec2(0.3, height - 0.4), m.vec2(0.46, height - 0.2), m.vec2(0.46, height), m.vec2(0, height)}
    SkyGround.addCopies(court, graphics3d.newMesh(primitives.lathe(outline, {segments = 32})), '#FFEFE6D4', feet)
    local span = 2 * SkyGround.columnsAt * math.sin(math.pi / SkyGround.columns) + 0.12
    SkyGround.addCopies(court, graphics3d.newMesh(primitives.roundedBox({size = m.vec3(span, 0.6, 0.9), radius = 0.03, segments = 2})), '#FFE3D7C0', beams)

    local wall = graphics3d.newMesh(primitives.cylinder({topRadius = SkyGround.wallAt, bottomRadius = SkyGround.wallAt, height = height, radialSegments = 96, capped = false}))
    court:add({mesh = wall, materials = {graphics3d.newMaterial({baseColor = '#FFC98F6B', roughness = 0.95, doubleSided = true})}, transform = m.compose(m.vec3(0, height / 2, 0))})
    self.court = court
end

-- Captures the court into the sky of the objects, which shows once it holds the six faces.
function SkyGround:capture()
    async.spawn(function()
        local probe = graphics3d.newCamera({position = m.vec3(0, SkyGround.eyeHeight, 0), nearPlane = 0.05, farPlane = 200, clear = 'environment'})
        local captured, message, failure = graphics3d.captureSkyAsync(self.court, probe, self.sky, {resolution = 1024, owner = self}):await()
        if captured then
            self.world.environment = captured
            self:eye().clear = 'environment'
        elseif failure.code ~= 'cancelled' then
            error(message, 0)
        end
    end)
end

-- The calls that lay the sky on the ground as the controls set it.
function SkyGround:source()
    local ground = self.lies and string.format('ground = {radius = %d, height = %.1f}', self.reach, self.height) or ''
    return table.concat({
        "local probe = graphics3d.newCamera({position = m.vec3(0, 1.6, 0), clear = 'environment'})",
        'graphics3d.captureSkyAsync(court, probe, sky, {resolution = 1024}):await()',
        string.format('sky.background = {%s}', ground),
        'world.environment = sky',
        "camera.clear = 'environment'",
    }, '\n')
end

function SkyGround:update(dt)
    SkyGround.super.update(self, dt)
    self:status(self.lies and string.format('The picture lies on the ground, seen from %.1f m, up to %d m away', self.height, self.reach) or 'The picture is far away on every side')
end

return SkyGround
