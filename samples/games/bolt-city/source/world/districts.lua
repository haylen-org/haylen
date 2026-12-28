-- The four districts of the city as the cells of one world: each loads as the player comes near, shows its skyline from afar and keeps what the player moved in it.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local timer = require('haylen.timer')

local Crowns = require('world.crowns')
local config = require('config')

local Districts = haylen.class('Districts')

-- How far the boats of the harbor rise and lean on the water, in meters and radians.
Districts.boatRise = 0.12
Districts.boatLean = 0.05

function Districts:init(world, owner, saved)
    self.map = assets.json('data/city.json')
    self.parts = {}
    self.listeners = {loaded = {}, unloading = {}}
    self.cells = nodes3d.newWorldCells(world, {loadDistance = config.streaming.load, unloadMargin = config.streaming.margin, owner = owner})
    for _, district in ipairs(config.districts) do
        self:addCell(district.name, saved and saved[district.name])
    end
    self.cells:on('loaded', function(event) self:open(event.name) end, {owner = owner})
    self.cells:on('unloading', function(event) self:close(event.name) end, {owner = owner})
end

function Districts:addCell(name, overrides)
    local bounds = self.map.cells[name]
    self.cells:add({
        name = name,
        prefab = 'districts/' .. name .. '/' .. name .. '.prefab',
        farPrefab = 'skyline/' .. name .. '.prefab',
        bounds = m.box3d(m.vec3(table.unpack(bounds.min)), m.vec3(table.unpack(bounds.max))),
        group = name,
        overrides = overrides,
    })
end

-- Calls `listener` with the name and the parts of a district as it starts to stand, or as it starts to leave.
function Districts:on(state, listener)
    table.insert(self.listeners[state], listener)
end

function Districts:tell(state, name, parts)
    for _, listener in ipairs(self.listeners[state]) do
        listener(name, parts)
    end
end

-- Loads what is in reach of a point and hands the share that stands to `onProgress`.
function Districts:loadAsync(point, owner, onProgress)
    local done = false
    haylen.spawn(function()
        while not done do
            onProgress(self.cells.progress)
            timer.waitAsync(0.05, {owner = owner}):await()
        end
    end, {owner = owner})
    local failures = self.cells:loadAsync(point, {owner = owner}):await()
    done = true
    if #failures > 0 then
        error(table.concat(failures, '\n'), 0)
    end
end

-- Sorts the nodes of a district that move or change into its parts.
function Districts:open(name)
    local root = self.cells:node(name)
    local parts = {root = root, lamps = {}, floats = {}, signals = {x = {}, z = {}}, crowns = Crowns.gather(root:children()), relay = root:find('relay-1')}
    for _, node in ipairs(root:children()) do
        if node:hasTag('signal-x') then
            table.insert(parts.signals.x, node)
        elseif node:hasTag('signal-z') then
            table.insert(parts.signals.z, node)
        elseif node:hasTag('float') then
            table.insert(parts.floats, {node = node, place = node.position, turn = node.rotation})
        else
            local light = node:find('light')
            if light then
                table.insert(parts.lamps, {place = light.worldPosition, light = light:component('light3d')})
            end
        end
    end
    self.parts[name] = parts
    self:tell('loaded', name, parts)
end

function Districts:close(name)
    self:tell('unloading', name, self.parts[name])
    self.parts[name] = nil
    self.cells:saveOverrides(name)
end

-- What the player moved in the districts, for a saved game. The districts that stand write theirs first.
function Districts:overrides()
    local saved = {}
    for _, district in ipairs(config.districts) do
        if self.parts[district.name] then
            self.cells:saveOverrides(district.name)
        end
        saved[district.name] = self.cells:overrides(district.name)
    end
    return saved
end

function Districts:isLoaded(name)
    return self.parts[name] ~= nil
end

-- The name of the district around a point.
function Districts.at(point)
    local north, west = point.z < 0, point.x < 0
    if north then
        return west and 'old-town' or 'downtown'
    end
    return west and 'harbor' or 'park'
end

function Districts:update(point, dt)
    self.cells:update(point, dt)
    self:rockBoats(dt)
end

function Districts:rockBoats(dt)
    self.time = (self.time or 0) + dt
    for _, parts in pairs(self.parts) do
        for index, float in ipairs(parts.floats) do
            local wave = self.time * 0.9 + index * 1.7
            float.node.position = float.place + m.vec3(0, math.sin(wave) * Districts.boatRise, 0)
            float.node.rotation = float.turn * m.fromAxisAngle(m.vec3(0, 0, 1), math.sin(wave * 0.8) * Districts.boatLean)
        end
    end
end

-- Lets every district leave while its nodes stand, so each one tells its listeners.
function Districts:unload()
    self.cells:update({}, 0)
end

return Districts
