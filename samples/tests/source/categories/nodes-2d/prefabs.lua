-- Prefabs in prefabs: the file of a camp names the file of the tank three times and says only what each tank changes, a bigger leader, a scout without a turret and a guard with its barrel up. The camp builds one node in each frame and shows once the last one stands, and a save from an older version of the camp loads without the change whose node the camp no longer has, which the test names.
local assets = require('haylen.assets')
local async = require('async')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Prefabs = haylen.class('Prefabs', Test)

Prefabs.view = {620, 470}
Prefabs.cell = 60
Prefabs.grass = {16, 16, 128, 128}
Prefabs.flowers = {176, 16, 128, 128}
Prefabs.flowerShare = 0.035
-- What a player saved with an older version, whose tanks had a mast on the turret: the player had moved the scout and the guard outward and turned the mast.
Prefabs.save = {dimension = 2, prefab = 'nodes-2d/camp.prefab', nodes = {scout = {x = -230}, guard = {x = 230}, ['leader/turret/mast'] = {rotation = 0.3}}}

Prefabs.code = [[
-- camp.prefab: {"prefab": "tank.prefab", "name": "scout", "x": -190, "nodes": {"turret": false}}
nodes.setBuildBudget(0)  -- One node in each frame.
local camp = tree:instantiateAsync(assets.load('camp.prefab'), {owner = self}):await()
camp = tree:load(save, {onMissing = function(missing)  -- A node that an update took away.
    print(missing.path .. ' is not in ' .. missing.prefab)
end})]]

assets.defineGroups({groups = {prefabs = {'nodes-2d/', {path = 'tiled/tiles/terrain.png', options = {filter = 'linear'}}}}})

function Prefabs:load(context)
    context:preloadAsync('prefabs'):await()
end

function Prefabs:unload()
    assets.unloadGroup('prefabs')
end

function Prefabs:enter()
    self.tree = nodes2d.tree(scene.world(self))
    self.budget = nodes.buildBudget()
    self.camp = nil
    self.building = false
    self.frames = 0
    self:buildGround()
    self:frame{
        code = Prefabs.code,
        view = Prefabs.view,
        hint = 'Every tank comes from one file. The camp says only what each of them changes, so a new look of the tank reaches all three.',
        controls = {
            ui.button{id = 'build', text = 'Build the camp over frames', onClick = function() self:build() end},
            ui.button{id = 'load', text = 'Load a save of an older version', onClick = function() self:loadSave() end},
            ui.label{text = 'Leader: 1.5 times the size.', color = 'textMuted'},
            ui.label{text = 'Scout: no turret.', color = 'textMuted'},
            ui.label{text = 'Guard: its barrel up.', color = 'textMuted'},
        },
    }
    self:build()
end

-- The budget belongs to the whole app, so the test gives it back.
function Prefabs:exit()
    nodes.setBuildBudget(self.budget)
    Prefabs.super.exit(self)
end

function Prefabs:buildGround()
    local cell = Prefabs.cell
    self.ground = graphics2d.newTileLayer(assets.texture('tiled/tiles/terrain.png', {filter = 'linear'}), {cellWidth = cell, cellHeight = cell})
    self.ground:defineFrame(1, {source = Prefabs.grass, width = cell, height = cell})
    self.ground:defineFrame(2, {source = Prefabs.flowers, width = cell, height = cell})
    local random = m.random(7)
    for row = -20, 20 do
        for column = -40, 40 do
            self.ground:setCell(column, row, random:chance(Prefabs.flowerShare) and 2 or 1)
        end
    end
end

function Prefabs:clear()
    if self.camp then
        self.camp:destroy()
        self.camp = nil
    end
end

-- A budget of zero still takes one step in each frame, which spreads the camp over enough frames to see it build.
function Prefabs:build()
    if self.building then
        return
    end
    self:clear()
    self.building = true
    self.frames = 0
    nodes.setBuildBudget(0)
    async.spawn(function()
        local camp = self.tree:instantiateAsync(assets.load('nodes-2d/camp.prefab'), {owner = self}):await()
        if not camp then
            return
        end
        self.camp = camp
        self.building = false
        self:status(string.format('The camp and its three tanks hold %d nodes, which joined over %d frames and showed together.', self.tree.size, self.frames))
        self:log('Built %s with %d nodes from %s.', camp.name, self.tree.size, camp.prefab)
    end)
end

function Prefabs:loadSave()
    if self.building then
        return
    end
    self:clear()
    local lost = {}
    self.camp = self.tree:load(Prefabs.save, {onMissing = function(missing)
        lost[#lost + 1] = missing.path
        self:log('The save changes "%s", which "%s" does not have.', missing.path, missing.prefab)
    end})
    self:status(string.format('The scout and the guard stand where the save left them. The camp no longer has "%s", so that change is left out.', table.concat(lost, '", "')))
end

function Prefabs:update(dt)
    Prefabs.super.update(self, dt)
    if self.building then
        self.frames = self.frames + 1
        self:status(string.format('The camp builds: %d nodes stand, and none shows before the last one.', self.tree.size))
    end
end

function Prefabs:draw()
    self.ground:draw(0, 0, {layer = -20})
    self.tree:draw()
end

return Prefabs
