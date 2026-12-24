-- Baked light: a room with its front open, whose light the command `haylen app bake lightmaps` worked out from `brick-room.glb` into `brick-room-lit.glb`. The lamp over the bricks is baked whole, with the light that it throws around the room. The sun is a mixed light: the app draws it and the shadow of the walker, while its bounces and the shadows of the room are baked. The walker and the globe take the light of the baked probes. The person compares the room with the same file without baked light, turns off the direction of the light, by which the bricks show their relief, and the cubic reading, and moves the distance where the shadows of the app end and those of the bake go on.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local BakedLight = haylen.class('BakedLight', Stage3D)

BakedLight.yaw = 0
BakedLight.pitch = math.rad(13)
BakedLight.bounds = m.box3d({-2.12, 0, -1.62}, {2.12, 2.84, 1.5})

BakedLight.files = {baked = 'graphics-3d/brick-room-lit.glb', plain = 'graphics-3d/brick-room.glb', walker = 'animation-3d/buddy.glb'}

-- The floor of the room lies this far over the plinth, the thickness of its slab in meters.
BakedLight.floor = 0.12

-- The light of the sky that the bake took too, for the plinth outside the room.
BakedLight.sky = {color = '#FFCFE2F5', ambientIntensity = 2.4, reflectionIntensity = 2.4}

-- The distances from the camera in meters where the shadows of the sun may end, from in front of the room to behind it.
BakedLight.nearest = 3
BakedLight.farthest = 20

-- The walker goes around an oval of two straight lines with a half circle at each end, in meters, across the patch of sun, with its clip slowed down to a stroll of so many meters per second.
BakedLight.path = {half = 0.8, radius = 0.42, middle = m.vec3(0.05, 0, 0.35)}
BakedLight.stride = 0.7
BakedLight.pace = 0.85

BakedLight.code = [[
local room = assets.load('graphics-3d/brick-room-lit.glb')
local sun = room:instantiate(tree):find('Sun'):component('light3d')
sun:set('castsShadows', true)
sun:set('shadowDistance', 20)]]

function BakedLight:enter()
    self.baked, self.directed, self.smooth, self.walking = true, true, true, true
    self.distance = BakedLight.farthest
    self.walked = 0
    self.rooms, self.suns, self.surfaces = {}, {}, {}
    self:look({bounds = BakedLight.bounds, yaw = BakedLight.yaw, pitch = BakedLight.pitch})
    self:ground({size = m.vec2(6, 4.8)})

    -- The sun of the file lights the stage in place of its own rig.
    local rig = self:rig()
    rig.sun.visible = false
    rig.sky.visible = false
    self:renderWorld().environment = lighting3d.newEnvironment(BakedLight.sky)

    self:loadRoom('baked')
    self:loadRoom('plain')
    self:loadWalker()
    self:frame({
        hint = 'The lamp and the light that bounces around the room cost one image, and the walker in the patch of sun still throws its shadow. Turn the direction off and the bricks beside the lamp go flat. Bring the shadow distance close: the window keeps its shadow on the floor, which the bake holds, and only the walker loses its own.',
        controls = {
            ui.toggle{id = 'baked', text = 'Baked light', checked = self.baked, onChange = function(event) self:pick('baked', event.checked) end},
            ui.toggle{id = 'direction', text = 'Direction of the light', checked = self.directed, onChange = function(event) self:pick('directed', event.checked) end},
            ui.toggle{id = 'cubic', text = 'Cubic reading', checked = self.smooth, onChange = function(event) self:pick('smooth', event.checked) end},
            ui.formField{label = 'Shadow distance', ui.slider{id = 'distance', min = BakedLight.nearest, max = BakedLight.farthest, step = 0.5, value = self.distance, showValue = true, decimals = 1, onChange = function(event) self:pick('distance', event.value) end}},
            ui.toggle{id = 'walking', text = 'Walk', checked = self.walking, onChange = function(event) self:walk(event.checked) end},
        },
    })
    self:showCode()
end

-- Loads one of the two files of the room in the background and stands it on the plinth.
function BakedLight:loadRoom(name)
    haylen.spawn(function()
        local model = assert(assets.loadAsync(BakedLight.files[name], 'model3d', {owner = self}):await())
        local root = model:instantiate(nodes3d.tree(self:nodesWorld()), {position = m.vec3(0, BakedLight.floor, 0)})
        self.rooms[name] = root
        self.suns[name] = root:find('Sun'):component('light3d')
        self.suns[name]:set('castsShadows', true)
        if name == 'baked' then
            self:keepDirections(model)
        end
        self:apply()
    end, {owner = self})
end

-- Keeps the map of the direction of each material, which the switch takes away and gives back.
function BakedLight:keepDirections(model)
    for _, material in ipairs(model.materials) do
        if material.lightMap then
            self.surfaces[#self.surfaces + 1] = {material = material, direction = material.lightMapDirection}
        end
    end
end

function BakedLight:loadWalker()
    haylen.spawn(function()
        local model = assert(assets.loadAsync(BakedLight.files.walker, 'model3d', {owner = self}):await())
        self.walker = model:instantiate(nodes3d.tree(self:nodesWorld()))
        self.animator = animation3d.animator(self.walker:component('animator3d'))
        self.animator.clip = 'walk'
        self.animator.speed = BakedLight.stride
        self:walk(self.walking)
        self:placeWalker()
    end, {owner = self})
end

function BakedLight:pick(name, value)
    self[name] = value
    self:apply()
end

-- Shows the picked room and gives the materials and the suns the values of the switches.
function BakedLight:apply()
    for name, root in pairs(self.rooms) do
        root.enabled = (name == 'baked') == self.baked
        self.suns[name]:set('shadowDistance', self.distance)
    end
    self:paintLight(self.directed, self.smooth)
    self:showCode()
end

-- Gives the materials of the baked room the map of the direction or takes it away, and picks how they read their light.
function BakedLight:paintLight(directed, smooth)
    for _, surface in ipairs(self.surfaces) do
        surface.material.lightMapDirection = directed and surface.direction or nil
        surface.material.lightMapBicubic = smooth
    end
end

function BakedLight:walk(on)
    self.walking = on
    if self.animator then
        self.animator.paused = not on
    end
end

-- Stands the walker on the oval, `walked` meters from its start, with its face along its way.
function BakedLight:placeWalker()
    local half, radius = BakedLight.path.half, BakedLight.path.radius
    local straight, turn = half * 2, math.pi * radius
    local along = self.walked % (2 * (straight + turn))
    local back = along >= straight + turn
    along = back and along - straight - turn or along
    local angle = math.max(along - straight, 0) / radius
    local place = m.vec3(math.min(along, straight) - half + math.sin(angle) * radius, 0, math.cos(angle) * radius)
    local way = m.vec3(math.cos(angle), 0, -math.sin(angle))
    if back then
        place, way = -place, -way
    end
    self.walker.position = place + BakedLight.path.middle + m.vec3(0, BakedLight.floor, 0)
    self.walker.rotation = m.fromAxisAngle(m.up(), math.atan(way.x, way.z))
end

function BakedLight:showCode()
    local file = self.baked and BakedLight.files.baked or BakedLight.files.plain
    local lines = {
        string.format("local room = assets.load('%s')", file),
        "local sun = room:instantiate(tree):find('Sun'):component('light3d')",
        "sun:set('castsShadows', true)",
        string.format("sun:set('shadowDistance', %.1f)", self.distance),
    }
    if self.baked then
        lines[#lines + 1] = string.format('bricks.lightMapDirection = %s', self.directed and 'direction' or 'nil')
        lines[#lines + 1] = string.format('bricks.lightMapBicubic = %s', self.smooth)
    end
    self:setCode(table.concat(lines, '\n'))
end

function BakedLight:update(dt)
    BakedLight.super.update(self, dt)
    if self.walker and self.walking then
        self.walked = self.walked + BakedLight.pace * dt
        self:placeWalker()
    end
    self:status(string.format('%s, shadows of the app up to %.1f m', self.baked and 'Baked lamp, mixed sun' or 'Real-time lamp and sun', self.distance))
end

-- The materials belong to the model, which another test may still share, so they get their maps back.
function BakedLight:exit()
    self:paintLight(true, true)
    BakedLight.super.exit(self)
end

return BakedLight
