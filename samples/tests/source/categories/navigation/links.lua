-- Links of a navigation mesh across gaps that its surface does not cover: a cliff whose top the ground reaches only through a ladder that the bake placed, a jump down that goes one way and a pair of teleport pads that the test adds while it runs. Two walkers of a crowd head for the goal that the person drags or taps: the gold one crosses every link by its kind on its own, and the blue one waits at the start of a link until its climb ends, the way an app plays an animation. The person turns each link on and off. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local spatial3d = require('haylen.spatial3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Links = haylen.class('Links', Stage3D)

Links.yaw = math.rad(-35)
Links.pitch = math.rad(32)

-- The ground and the cliff, in meters, and the ends and the options of each link.
Links.floor = {center = {-1, -0.25, 0}, half = {9, 0.25, 6}}
Links.cliff = {center = {4, 1.5, 0}, half = {4, 1.5, 4}}
Links.links = {
    {key = 'ladder', text = 'Ladder', from = m.vec3(-0.8, 0, -2.5), to = m.vec3(0.8, 3, -2.5), options = {kind = 'ladder'}},
    {key = 'jump', text = 'Jump down', from = m.vec3(0.8, 3, 2.5), to = m.vec3(-2, 0, 2.5), options = {kind = 'jump', bidirectional = false}},
    {key = 'teleport', text = 'Teleport', from = m.vec3(-7, 0, -4), to = m.vec3(6, 3, 2.5), options = {kind = 'teleport'}},
}

-- How long the blue walker takes to climb a link before the test lets it go on.
Links.climbTime = 1

-- The names of the palette of the stage that paint the walkers and the links.
Links.paints = {gold = 'accent', blue = 'body', ladder = 'wood', jump = 'bad', teleport = 'good'}

function Links:enter()
    self.goal = m.vec3(5, 3, -1)
    self.ids = {}
    self.last = 'No walker took a link yet'
    self:showLevel()
    self:look({bounds = m.box3d({-10, 0, -6}, {8, 3.2, 6})})
    self:ground({size = m.vec2(18, 12), center = m.vec2(-1, 0)})
    self:label({text = 'Ladder', at = m.vec3(-0.12, 3.1, Links.links[1].from.z), size = 0.5})
    self:label({text = 'Jump down', at = m.vec3(-0.6, 1.8, 2.5), size = 0.5})
    self:label({text = 'Teleport', at = Links.links[3].from, size = 0.6})
    self:label({text = 'Teleport', at = Links.links[3].to, size = 0.6})
    self:legend({{'accent', 'Gold walker'}, {'body', 'Blue walker'}})

    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, box = m.box3d({-10, 0, -6}, {8, 3, 6}), get = function() return self.goal end, set = function(point) self:moveGoal(point) end})
    local toggles = {}
    for _, link in ipairs(Links.links) do
        toggles[#toggles + 1] = ui.toggle{id = link.key, text = link.text, checked = true, onChange = function(event) self:setLink(link, event.checked) end}
    end
    self:frame({
        hint = 'The cliff has no ramp, so only the links reach its top. The gold walker climbs the ladder, takes the teleport and jumps down by itself, and the blue walker waits a second at the start of each link before it goes on. The jump goes down only. Turn the links off to see the walkers stop at the foot of the cliff.',
        act = 'Put the goal where the view meets the mesh',
        code = self:source(),
        controls = {ui.column{gap = 12, children = toggles}},
    })
end

-- Draws the cliff on the plinth of the stage, whose top is the ground, and bakes them with the ladder, adds the jump and the teleport to the mesh, and starts the walkers.
function Links:showLevel()
    local world = self:renderWorld()
    local geometry = navigation3d.newSourceGeometry()
    local box = shapes.box(1)
    self.box = box
    geometry:addBox(m.obb3d(Links.floor.center, nil, Links.floor.half))
    NavDrawing.block(world, box, self:material('stone'), Links.cliff.center, Links.cliff.half, geometry)
    local ladder = Links.links[1]
    geometry:addLink(ladder.from, ladder.to, ladder.options)
    self.mesh = navigation3d.buildNavMesh(geometry, {agentRadius = 0.4, tileSize = 16})
    self.ids.ladder = 1
    for index = 2, #Links.links do
        local link = Links.links[index]
        self.ids[link.key] = self.mesh:addLink(link.from, link.to, link.options)
    end
    NavDrawing.surface(world, self.mesh, self:material('water', {opacity = 0.5, doubleSided = true}))
    self.picker = spatial3d.newMeshBvh(self.mesh:triangles())
    self:showLinks(world)

    self.crowd = navigation3d.newCrowd(self.mesh, {maxAgents = 4, maxAgentRadius = 0.4})
    local body = NavDrawing.cylinder(0.4, 1.6)
    self.walkers = {}
    for index, walker in ipairs({{key = 'gold', text = 'Gold', traversal = 'automatic'}, {key = 'blue', text = 'Blue', traversal = 'manual'}}) do
        walker.id = self.crowd:addAgent({position = m.vec3(-6, 0, 3 - index * 2), radius = 0.4, maxSpeed = 3, linkTraversal = walker.traversal})
        walker.instance = world:add({mesh = body, materials = {self:material(Links.paints[walker.key])}})
        walker.climb = nil
        self.crowd:setTarget(walker.id, self.goal)
        self.walkers[index] = walker
    end
    self.route = NavDrawing.Line(world, box, self:material('accent'), 0.1)
    self.goalMarker = world:add({mesh = shapes.sphere(0.3), materials = {self:material('bad')}})
end

-- Each link shows what crosses it: the rails and rungs of the ladder, the arc of the jump and the two pads of the teleport.
function Links:showLinks(world)
    self.linkParts = {}
    local ladder = Links.links[1]
    local wood = self:material(Links.paints.ladder)
    local parts = {}
    for _, side in ipairs({-0.45, 0.45}) do
        parts[#parts + 1] = world:add({mesh = self.box, materials = {wood}, transform = m.compose({-0.12, 1.5, ladder.from.z + side}, nil, {0.1, 3.2, 0.1})})
    end
    for rung = 1, 9 do
        parts[#parts + 1] = world:add({mesh = self.box, materials = {wood}, transform = m.compose({-0.12, rung * 0.32, ladder.from.z}, nil, {0.08, 0.06, 0.9})})
    end
    self.linkParts.ladder = parts

    local jump = Links.links[2]
    local arc = {}
    for step = 0, 12 do
        local share = step / 12
        arc[#arc + 1] = jump.from + (jump.to - jump.from) * share + m.vec3(0, math.sin(share * math.pi) * 1.2, 0)
    end
    local line = NavDrawing.Line(world, self.box, self:material(Links.paints.jump), 0.08)
    line:show(arc)
    self.linkParts.jump = line.legs

    local teleport = Links.links[3]
    local pad = NavDrawing.cylinder(0.6, 0.06)
    local glow = self:material(Links.paints.teleport, {emissive = 2})
    self.linkParts.teleport = {
        world:add({mesh = pad, materials = {glow}, transform = m.compose(teleport.from)}),
        world:add({mesh = pad, materials = {glow}, transform = m.compose(teleport.to)}),
    }
end

-- Adds the link again under a new id, or removes it, and shows or hides what crosses it.
function Links:setLink(link, on)
    if on then
        self.ids[link.key] = self.mesh:addLink(link.from, link.to, link.options)
    else
        self.mesh:removeLink(self.ids[link.key])
        self.ids[link.key] = nil
    end
    for _, part in ipairs(self.linkParts[link.key]) do
        part.visible = on
    end
end

-- The goal snaps to the mesh near the point, on the ground or on the cliff, and every walker heads for it.
function Links:moveGoal(point)
    local spot = self.mesh:findNearest(point, {searchExtents = {1, 4, 1}})
    if not spot then
        return
    end
    self.goal = spot.position
    for _, walker in ipairs(self.walkers) do
        self.crowd:setTarget(walker.id, self.goal)
    end
end

function Links:act(ray)
    local hit = self.picker:raycast(ray)
    if hit then
        self:moveGoal(hit.point)
    end
end

-- Steps the crowd, names the last walker that reached a link, and lets the blue walker go on once its climb ends.
function Links:walk(dt)
    self.crowd:step(dt)
    for _, entry in ipairs(self.crowd:linkEntries()) do
        for _, walker in ipairs(self.walkers) do
            if walker.id == entry.agent then
                self.last = string.format('%s took the %s %d', walker.text, entry.kind, entry.link)
                if walker.traversal == 'manual' then
                    walker.climb = Links.climbTime
                end
            end
        end
    end
    for _, walker in ipairs(self.walkers) do
        if walker.climb then
            walker.climb = walker.climb - dt
            if walker.climb <= 0 then
                walker.climb = nil
                self.crowd:completeLink(walker.id)
            end
        end
        walker.instance.transform = m.compose(self.crowd:position(walker.id))
    end
end

-- The calls with the links that are on and the goal on screen.
function Links:source()
    local lines = {"level:addLink({-0.8, 0, -2.5}, {0.8, 3, -2.5}, {kind = 'ladder'})"}
    if self.ids.jump then
        lines[#lines + 1] = "local jump = mesh:addLink({0.8, 3, 2.5}, {-2, 0, 2.5}, {kind = 'jump', bidirectional = false})"
    end
    if self.ids.teleport then
        lines[#lines + 1] = "local pads = mesh:addLink({-7, 0, -4}, {6, 3, 2.5}, {kind = 'teleport'})"
    end
    if not self.ids.ladder then
        lines[#lines + 1] = 'mesh:removeLink(1)'
    end
    lines[#lines + 1] = "local blue = crowd:addAgent({position = {-6, 0, -1}, linkTraversal = 'manual'})"
    lines[#lines + 1] = string.format('crowd:setTarget(blue, m.vec3(%.1f, %.1f, %.1f))', self.goal.x, self.goal.y, self.goal.z)
    lines[#lines + 1] = 'crowd:completeLink(blue)'
    return table.concat(lines, '\n')
end

function Links:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- The line shows the path of the gold walker, whose points that start a link carry its id.
function Links:update(dt)
    Links.super.update(self, dt)
    self:walk(dt)
    local gold = self.walkers[1]
    local path = self.mesh:findPath(self.crowd:position(gold.id), self.goal)
    if path.status ~= 'outside' then
        self.route:show(path.points)
    else
        self.route:hide()
    end
    self.goalMarker.transform = m.compose(self.goal + m.vec3(0, 0.3, 0))
    self:showCode()

    local crossings = 0
    for _, link in ipairs(path.links) do
        if link ~= 0 then
            crossings = crossings + 1
        end
    end
    local blue = self.walkers[2]
    local blueState = blue.climb and 'climbs' or self.crowd:state(blue.id)
    self:status(string.format('Links %d, the gold path crosses %d. Gold %s, blue %s. %s.', self.mesh.linkCount, crossings, self.crowd:state(gold.id), blueState, self.last))
end

return Links
