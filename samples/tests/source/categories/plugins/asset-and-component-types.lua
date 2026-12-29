-- An asset type and two component types that an app adds as a plugin does: files of the extension ".course", rows of characters that become the blocks, the coins and the platforms of a course, a type whose hooks and methods run each coin, and a type whose one function moves every platform. The person drags a magnet that the coins fly to, picks the file and turns it around, changes the properties of every coin and platform, and takes the type of the platforms away, which takes its components off the nodes.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Course = require('categories.plugins.course')
local NodeMeshes = require('categories.animation-3d.node-meshes')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')

local AssetAndComponentTypes = haylen.class('AssetAndComponentTypes', Stage3D)

AssetAndComponentTypes.yaw = math.rad(-16)
AssetAndComponentTypes.pitch = math.rad(14)

-- The box of a course of 12 columns and 5 rows, which the camera frames whole.
AssetAndComponentTypes.bounds = m.box3d({-3, 0, -0.45}, {3, 2.5, 0.6})

-- The files of the test, and one with a character that stands for nothing, which the type refuses.
AssetAndComponentTypes.courseItems = {{id = 'steps', text = 'Steps'}, {id = 'bridge', text = 'Bridge'}}
AssetAndComponentTypes.brokenFile = 'plugins/broken.course'

-- The wall in front of the course that the magnet moves on, its speed while it gathers the coins by itself, in meters per second, and how long a cleared course waits before it starts again.
AssetAndComponentTypes.magnetWall = m.box3d({-2.9, 0.2, 0.55}, {2.9, 2.45, 0.55})
AssetAndComponentTypes.magnetSpeed = 1.1
AssetAndComponentTypes.magnetColor = '#FFB899F2'
AssetAndComponentTypes.restTime = 1.5

-- How long a coin flies to the magnet, in seconds, and how fast coins and platforms move, in radians each second.
AssetAndComponentTypes.flightTime = 0.35
AssetAndComponentTypes.coinSpeed = 2.4
AssetAndComponentTypes.platformSpeed = 1.3

function AssetAndComponentTypes:enter()
    self.results = Results(self.entry.code)
    self.tree = nodes3d.tree(scene.world(self))
    self.file, self.mirrored = 'steps', false
    self.reach, self.travel = 0.45, 0.35
    self.magnet = m.vec3(-2.4, 1.2, 0.55)
    self.touring, self.restLeft = true, AssetAndComponentTypes.restTime
    self.platformTime = 0
    self.caught = 0

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    self.looks = Course.makeLooks()
    self:look({bounds = AssetAndComponentTypes.bounds})
    self:ground()
    self.ring = world:add({mesh = Props.mesh('magnet ring', function() return graphics3d.primitives.torus({radius = 1, tube = 0.03, radialSegments = 10, tubularSegments = 64}) end), materials = {parts.material('lilac', {emissiveColor = parts.colors.lilac, emissiveStrength = 1.5})}, castsShadows = false})

    self:addCourseType()
    self:addCoinType()
    self:addPlatformType()
    self:build()
    self:checkFiles()

    self:addHandle({id = 'magnet', text = 'Magnet', plane = 'wall', box = AssetAndComponentTypes.magnetWall, color = AssetAndComponentTypes.magnetColor, get = function() return self.magnet end, set = function(point) self.touring = false self.magnet = point end})
    self:legend({{'#FFFFC74D', 'Coin'}, {'#FFF57A61', 'Platform'}, {AssetAndComponentTypes.magnetColor, 'Reach of a coin around the magnet'}})
    self:frame({
        hint = 'An asset type of the app reads the course from a text file, one character for one cell. Each coin carries a component whose hooks turn it and whose method "catch" sends it to the magnet once the magnet comes within its reach. One function moves every platform. Take the type of the platforms away, and its components leave their nodes, which then rest.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Course file', ui.stepper{id = 'file', items = AssetAndComponentTypes.courseItems, selected = self.file, loop = true, onChange = function(event) self.file = event.selected self:rebuild() end}},
            ui.toggle{id = 'mirrored', text = 'Load the course mirrored', checked = false, onChange = function(event) self.mirrored = event.checked self:rebuild() end},
            ui.formField{label = 'Reach of the coins', ui.slider{id = 'reach', min = 0.2, max = 1.2, step = 0.05, value = self.reach, showValue = true, decimals = 2, onChange = function(event) self:setReach(event.value) end}},
            ui.formField{label = 'Travel of the platforms', ui.slider{id = 'travel', min = 0, max = 0.5, step = 0.05, value = self.travel, showValue = true, decimals = 2, onChange = function(event) self:setTravel(event.value) end}},
            ui.toggle{id = 'platforms', text = 'Add the type of the platforms', checked = true, onChange = function(event) self:setPlatformType(event.checked) end},
            ui.button{id = 'again', text = 'Put the coins back', onClick = function() self:rebuild() end},
        },
    })
end

-- The app reads ".course" files: a load hands out an asset whose value is what `Course.read` returns.
function AssetAndComponentTypes:addCourseType()
    assets.addType({name = 'course', extensions = {'.course'}, options = {'mirrored'}, load = Course.read}, {owner = self})
end

-- The script of a coin: it turns and bobs, and flies to the magnet once the magnet comes within its reach. The table `coin` is the `self` of the hooks.
function AssetAndComponentTypes:addCoinType()
    nodes.addComponentType({
        name = 'coin',
        dimensions = {3},
        properties = {reach = {default = 0.45, range = {min = 0.2, max = 1.2, step = 0.05}, unit = 'meters', hint = 'How near the magnet catches the coin.'}},
        start = function(coin)
            coin.home = coin.node.position
            coin.time = coin.home.x
        end,
        update = function(coin, seconds)
            coin.time = coin.time + seconds
            coin.node.rotation = m.fromAxisAngle(m.vec3(0, 1, 0), coin.time * AssetAndComponentTypes.coinSpeed)
            if coin.flight then
                coin:fly(seconds)
                return
            end
            coin.node.position = coin.home + m.vec3(0, 0.04 * math.sin(coin.time * AssetAndComponentTypes.coinSpeed), 0)
            local way = self.magnet - coin.node.position
            if m.vec2(way.x, way.y):length() < coin.reach then
                coin:catch()
            end
        end,
        methods = {
            catch = function(coin)
                coin.flight = 0
                coin.from = coin.node.position
                self:countCoin()
            end,
            fly = function(coin, seconds)
                coin.flight = coin.flight + seconds / AssetAndComponentTypes.flightTime
                if coin.flight >= 1 then
                    coin.node:destroy()
                    return
                end
                coin.node.position = coin.from + (self.magnet - coin.from) * coin.flight
                local size = 1 - 0.7 * coin.flight
                coin.node.scale = m.vec3(size, size, size)
            end,
        },
    }, {owner = self})
end

-- The type of the platforms runs one function for the list of all of them in each frame.
function AssetAndComponentTypes:addPlatformType()
    self.platformType = nodes.addComponentType({
        name = 'platform',
        dimensions = {3},
        properties = {home = m.vec3(0, 0, 0), lifts = false, travel = {default = 0.35, range = {min = 0, max = 0.5, step = 0.05}, unit = 'meters'}},
        run = function(list, seconds)
            self.platformTime = self.platformTime + seconds
            local share = math.sin(self.platformTime * AssetAndComponentTypes.platformSpeed)
            for _, node in ipairs(list) do
                local platform = node:component('platform')
                local way = platform:get('travel') * share
                node.position = platform:get('home') + (platform:get('lifts') and m.vec3(0, way, 0) or m.vec3(way, 0, 0))
            end
        end,
    }, {owner = self})
end

function AssetAndComponentTypes:loadCourse()
    return assets.load(string.format('plugins/%s.course', self.file), nil, {mirrored = self.mirrored})
end

-- Builds the course of the file, and gives its coins and platforms the components of the types.
function AssetAndComponentTypes:build()
    self.asset = self:loadCourse()
    self.course = Course(self.tree, self.meshes, self.looks, self.asset.value)
    self.left = #self.course.coins
    for _, node in ipairs(self.course.coins) do
        node:addComponent('coin', {reach = self.reach})
    end
    self:addPlatforms()
end

function AssetAndComponentTypes:addPlatforms()
    if not self.platformType.connected then
        return
    end
    for _, platform in ipairs(self.course.platforms) do
        platform.home = platform.home or platform.node.position
        platform.node:addComponent('platform', {home = platform.home, lifts = platform.lifts, travel = self.travel})
    end
end

function AssetAndComponentTypes:rebuild()
    self.course:destroy()
    self.restLeft = AssetAndComponentTypes.restTime
    self:build()
    self:setCode(self:source())
end

-- A property of a component is a value of the engine that anything may set, such as a slider or an editor.
function AssetAndComponentTypes:setReach(reach)
    self.reach = reach
    for _, node in ipairs(self.course.coins) do
        if node.valid then
            node:component('coin'):set('reach', reach)
        end
    end
    self:setCode(self:source())
end

function AssetAndComponentTypes:setTravel(travel)
    self.travel = travel
    if self.platformType.connected then
        for _, platform in ipairs(self.course.platforms) do
            platform.node:component('platform'):set('travel', travel)
        end
    end
    self:setCode(self:source())
end

-- Taking the type away takes its components off every node, so the platforms rest where they were, and the type added again gives them new ones.
function AssetAndComponentTypes:setPlatformType(added)
    if added then
        self:addPlatformType()
        self:addPlatforms()
    else
        self.platformType:disconnect()
    end
    self:setCode(self:source())
end

function AssetAndComponentTypes:countCoin()
    self.caught = self.caught + 1
    self.left = self.left - 1
    if self.caught == 1 then
        self.results:set('coin', 'pass', 'A method of a component catches its coin', 'The hook "update" of the coin called its method "catch" once the magnet came within its reach.')
    end
end

-- Loads with equal options share one asset, a load with another option makes its own, and a file that the type refuses fails with the sentence of the app.
function AssetAndComponentTypes:checkFiles()
    local file = 'plugins/steps.course'
    local again, turned = assets.load(file), assets.load(file, nil, {mirrored = true})
    local rows, back = again.value.rows, turned.value.rows
    local shared = again == assets.load(file) and again ~= turned and back[1] == rows[1]:reverse()
    self.results:set('type', shared and 'pass' or 'fail', 'The asset type reads the file with the options of the load', string.format('"%s" holds %d rows of %d cells, and its last row reads "%s", mirrored "%s".', file, #rows, again.value.columns, rows[#rows], back[#back]))

    local loaded, failure = pcall(assets.load, AssetAndComponentTypes.brokenFile)
    local named = not loaded and tostring(failure):find('Line 2 of the course', 1, true) ~= nil
    self.results:set('broken', named and 'pass' or 'fail', 'A file that the type refuses fails with the sentence of the app', loaded and 'The file was loaded.' or tostring(failure))
end

-- The magnet goes from coin to coin until the person moves it, and a cleared course starts again after a while.
function AssetAndComponentTypes:followTour(dt)
    if not self.touring then
        return
    end
    if self.left == 0 then
        self.restLeft = self.restLeft - dt
        if self.restLeft <= 0 then
            self:rebuild()
        end
        return
    end
    local nearest, best = nil, math.huge
    for _, node in ipairs(self.course.coins) do
        local way = node.valid and node.position - self.magnet
        local distance = way and m.vec2(way.x, way.y):length() or math.huge
        if distance < best then
            nearest, best = way, distance
        end
    end
    if nearest and best > 0.01 then
        self.magnet = self.magnet + m.vec3(nearest.x, nearest.y, 0) * math.min(AssetAndComponentTypes.magnetSpeed * dt / best, 1)
    end
end

-- The calls that add the types and load the course, with the values of the controls.
function AssetAndComponentTypes:source()
    local lines = {
        "assets.addType({name = 'course', extensions = {'.course'}, options = {'mirrored'}, load = function(bytes, path, options) return readRows(bytes, options) end}, {owner = self})",
        "nodes.addComponentType({name = 'coin', dimensions = {3}, properties = {reach = 0.45}, start = keepHome, update = turn, methods = {catch = catch}}, {owner = self})",
        "local platforms = nodes.addComponentType({name = 'platform', dimensions = {3}, properties = {travel = 0.35}, run = function(list, seconds) move(list, seconds) end}, {owner = self})",
        string.format("local course = assets.load('plugins/%s.course', nil, {mirrored = %s}).value", self.file, tostring(self.mirrored)),
        string.format("coinNode:addComponent('coin'):set('reach', %.2f)", self.reach),
        string.format("platformNode:addComponent('platform'):set('travel', %.2f)", self.travel),
    }
    if not self.platformType.connected then
        lines[#lines + 1] = 'platforms:disconnect()  -- The components of the platforms leave with their type.'
    end
    return table.concat(lines, '\n')
end

function AssetAndComponentTypes:update(dt)
    AssetAndComponentTypes.super.update(self, dt)
    self:followTour(dt)
    self.ring.transform = m.compose(self.magnet, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2), {self.reach, self.reach, self.reach})
    self:status(string.format('"%s" of the asset type "%s" holds %d coins, %d still there. Caught %d. %d platforms %s.', self.asset.path, self.asset.type, #self.course.coins, self.left, self.caught, #self.course.platforms, self.platformType.connected and 'move by their type' or 'rest without their type'))
end

-- The automatic run waits for the first coin.
function AssetAndComponentTypes:hasPendingSteps()
    return self.touring and self.caught == 0
end

-- The components move and destroy their nodes in the update of the trees, so the meshes follow them just before the frame draws.
function AssetAndComponentTypes:render()
    self.meshes:removeGone()
    self.meshes:place()
    AssetAndComponentTypes.super.render(self)
end

return AssetAndComponentTypes
