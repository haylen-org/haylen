-- Gaussian splats: the cottage as triangles on the left and as a cloud of twenty thousand soft ellipses on the right, which the asset type `splats3d` reads from a compressed file of the format SPZ in the background, the way a capture of a real place comes. The person drags a ball through both cottages, so the splats behind it hide and those in front of it cover it, turns the cottages, whose windows glint from their right side alone through the harmonics of the splats, and tints the cloud for the evening. The checks read the count, the degree, the color space and the bounds of the cloud, and the cloud that the instance draws.
local assets = require('haylen.assets')
local gltf = require('haylen.gltf')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local GaussianSplats = haylen.class('GaussianSplats', Stage3D)

GaussianSplats.panes = 2
GaussianSplats.titles = {'Triangles', 'Gaussian splats'}
GaussianSplats.file = 'models-3d/cottage.spz'
GaussianSplats.count = 20000
GaussianSplats.ballRadius = 0.22
GaussianSplats.turnSpeed = 0.4
GaussianSplats.evening = {r = 1, g = 0.62, b = 0.5, a = 1}
GaussianSplats.day = {r = 1, g = 1, b = 1, a = 1}

GaussianSplats.code = [[
local cloud = assets.loadAsync('models-3d/cottage.spz', 'splats3d', {owner = self}):await()
local instance = world:add({mesh = cloud.mesh, materials = {cloud.material}})
instance.splats = cloud
print(cloud.count, cloud.degree, cloud.colorSpace) -- 20000 1 srgb]]

function GaussianSplats:enter()
    self.angle = 0
    self.turning = false
    self.isEvening = false
    self.loading = true
    self.ballPoint = m.vec3(0.35, GaussianSplats.ballRadius + 0.1, 0.95)
    self.results = Results(self.entry.code)
    self.results:set('cloud', 'waiting', 'The file of splats loads with its colors and its bounds', 'The splats load.')
    self.results:set('drawn', 'waiting', 'The instance draws the cloud', 'The splats load.')
    self:look({bounds = m.box3d({-1.4, 0, -1.4}, {1.4, 2, 1.4})})
    self:ground()
    for pane, text in ipairs(GaussianSplats.titles) do
        self:title(pane, text)
    end

    self.model = Model(gltf.read('models-3d/cottage.glb'), {owner = self, world = self:renderWorld(1)})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = GaussianSplats.ballRadius, widthSegments = 48, heightSegments = 24}))
    self.balls = {}
    for pane = 1, 2 do
        self.balls[pane] = self:renderWorld(pane):add({mesh = ball, materials = {self:material('accent')}})
    end
    self:loadCloud()

    self:addHandle({id = 'ball', text = 'Ball', pane = 2, size = GaussianSplats.ballRadius, box = m.box3d({-1.1, self.ballPoint.y, -1.1}, {1.1, self.ballPoint.y, 1.1}), color = Test.warm, get = function() return self.ballPoint end, set = function(point) self:moveBall(point) end})
    self:moveBall(self.ballPoint)
    self:frame({
        hint = 'The right cottage has no triangles. Twenty thousand soft ellipses, each in its own color, blend from the farthest to the nearest, as captures of real places do. The ball is a mesh in both, so it hides the splats behind it.',
        controls = {
            ui.toggle{id = 'turn', text = 'Turn the cottages', checked = false, onChange = function(event) self.turning = event.checked end},
            ui.toggle{id = 'evening', text = 'Evening tint on the splats', checked = false, onChange = function(event) self:tint(event.checked) end},
        },
    })
end

-- Loads the cloud on the workers and draws it once it arrives.
function GaussianSplats:loadCloud()
    haylen.spawn(function()
        local cloud, message = assets.loadAsync(GaussianSplats.file, 'splats3d', {owner = self}):await()
        self.loading = false
        if not cloud then
            self.results:set('cloud', 'fail', 'The file ' .. GaussianSplats.file .. ' loads', tostring(message))
            return
        end
        self.cloud = cloud
        self.instance = self:renderWorld(2):add({mesh = cloud.mesh, materials = {cloud.material}, transform = self:turn()})
        self.instance.splats = cloud
        self:tint(self.isEvening)
        self:check()
    end, {owner = self})
end

function GaussianSplats:check()
    local cloud = self.cloud
    local bounds = cloud.bounds
    local held = cloud.count == GaussianSplats.count and cloud.degree == 1 and cloud.colorSpace == 'srgb'
    local fits = bounds.min.x < -1.3 and bounds.max.x > 1.3 and bounds.max.y > 1.8 and bounds.max.y < 2.2
    self.results:set('cloud', held and fits and 'pass' or 'fail', 'The file of splats loads with its colors and its bounds', string.format('The cloud holds %d splats of degree %d in "%s", %.2f meters wide and %.2f high.', cloud.count, cloud.degree, cloud.colorSpace, bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y))
    local same = self.instance.splats == cloud
    self.results:set('drawn', same and 'pass' or 'fail', 'The instance draws the cloud', same and 'The property "splats" of the instance is the cloud of the file.' or 'The property "splats" of the instance is another value.')
end

-- The turn of both cottages.
function GaussianSplats:turn()
    return m.compose({0, 0, 0}, m.fromAxisAngle(m.up(), self.angle), {1, 1, 1})
end

function GaussianSplats:moveBall(point)
    self.ballPoint = point
    for _, ball in ipairs(self.balls) do
        ball.transform = m.compose(point)
    end
end

-- The tint multiplies the colors of the splats in their own color space.
function GaussianSplats:tint(evening)
    self.isEvening = evening
    if self.instance then
        self.instance.tint = evening and GaussianSplats.evening or GaussianSplats.day
    end
end

function GaussianSplats:hasPendingSteps()
    return self.loading
end

function GaussianSplats:update(dt)
    GaussianSplats.super.update(self, dt)
    if self.turning then
        self.angle = (self.angle + dt * GaussianSplats.turnSpeed) % (2 * math.pi)
        self.model.root.rotation = m.fromAxisAngle(m.up(), self.angle)
        if self.instance then
            self.instance.transform = self:turn()
        end
    end
    if self.cloud then
        self:status(string.format('%d splats of degree %d in %d KB, %.2f meters high', self.cloud.count, self.cloud.degree, assets.fileSize(GaussianSplats.file) // 1024, self.cloud.bounds.max.y))
    else
        self:status(self.loading and 'The splats load in the background' or 'The splats did not load')
    end
end

function GaussianSplats:render()
    self.model:sync()
    GaussianSplats.super.render(self)
end

return GaussianSplats
