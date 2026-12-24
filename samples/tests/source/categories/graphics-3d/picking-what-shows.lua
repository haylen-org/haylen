-- Two ways to pick: a stalk that a skin bends, three balls that one batch draws, a grille whose holes show a ball behind it and a coin that faces the camera. A pointer sweeps over them, or stands where the person tapped, and each frame a ray and a pick through the GPU say what lies under it. The ray meets the triangles, so the holes of the grille stop it, while the GPU answers a few frames later with what the pixel shows, the ball behind the hole and the plinth, whose mesh keeps no triangles for rays. An outline marks what each one found.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local PickingWhatShows = haylen.class('PickingWhatShows', Stage3D)

PickingWhatShows.bounds = m.box3d({-1.55, 0, -0.75}, {1.6, 1.35, 0.5})
PickingWhatShows.yaw = math.rad(-12)
PickingWhatShows.pitch = math.rad(13)

-- The color of what the ray alone, the GPU alone and both of them find.
PickingWhatShows.colors = {ray = '#FFFFC93C', gpu = '#FF59E6FF', both = '#FF3BB88F'}

-- The bones of the stalk and the length of each in meters, the radius at its foot and its tip, and where it stands.
PickingWhatShows.bones = 6
PickingWhatShows.boneLength = 0.2
PickingWhatShows.footRadius = 0.14
PickingWhatShows.tipRadius = 0.08
PickingWhatShows.stalkPoint = m.vec3(-1.25, 0, 0)

-- The three balls of the batch, two on the ground and one on top of them.
PickingWhatShows.ballRadius = 0.18
PickingWhatShows.balls = {m.vec3(-0.68, 0.18, 0.15), m.vec3(-0.32, 0.18, 0.15), m.vec3(-0.5, 0.49, 0.15)}

-- The middle and the side of the grille, the centers and the radius of its holes as shares of half its side, and the ball behind it.
PickingWhatShows.grillePoint = m.vec3(0.5, 0.5, 0.2)
PickingWhatShows.grilleSide = 0.9
PickingWhatShows.holeCenter = 0.48
PickingWhatShows.holeRadius = 0.36
PickingWhatShows.hiddenBall = m.vec3(0.5, 0.42, -0.35)
PickingWhatShows.hiddenRadius = 0.42

-- The post of the coin, on whose top the coin turns to the camera, and the size of the coin.
PickingWhatShows.postPoint = m.vec3(1.32, 0, 0.1)
PickingWhatShows.postHeight = 0.6
PickingWhatShows.coinPixelsPerMeter = 200

-- The seconds that the pointer takes to each target and stays there.
PickingWhatShows.travel = 0.6
PickingWhatShows.stay = 0.9

PickingWhatShows.code = [[
local hit = world:raycast(camera:ray(x, y), {camera = camera})  -- At once.
haylen.spawn(function()
    -- A few frames later.
    local found = graphics3d.pickAsync(world, camera, x, y, {owner = self}):await()
    if found then
        found.instance.outline = {color = '#FF59E6FF', width = 3}
        print(found.copy, found.part, found.distance)
    end
end, {owner = self})]]

function PickingWhatShows:enter()
    self.time = 0
    self.count = 0
    self.sweeping = true
    self.rounds = 0
    self.step = 0
    self.point = m.vec2(0, 0)
    self.byRay, self.byGpu = nil, nil
    self.right = {ray = 0, gpu = 0}
    self:look({bounds = PickingWhatShows.bounds, yaw = PickingWhatShows.yaw, pitch = PickingWhatShows.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.subjects = {}
    self:buildStalk()
    self:buildBalls()
    self:buildGrille()
    self:buildCoin()

    -- Each target names the point that the pointer goes to and what the ray and the GPU find there.
    self.targets = {
        {at = function() return self:stalkTip() end, ray = 'the stalk', gpu = 'the stalk'},
        {at = function() return PickingWhatShows.balls[2] end, ray = 'ball 2', gpu = 'ball 2'},
        {at = function() return PickingWhatShows.balls[3] end, ray = 'ball 3', gpu = 'ball 3'},
        {at = function() return self:clearHole() end, ray = 'the grille', gpu = 'the red ball'},
        {at = function() return PickingWhatShows.grillePoint end, ray = 'the grille', gpu = 'the grille'},
        {at = function() return PickingWhatShows.postPoint + m.vec3(0, PickingWhatShows.postHeight + 0.24, 0) end, ray = 'the coin', gpu = 'the coin'},
        {at = function() return m.vec3(0, 0, 0.45) end, ray = 'nothing', gpu = 'the plinth'},
    }
    self.found = self:label({at = PickingWhatShows.grillePoint, text = ''})
    self:legend({{PickingWhatShows.colors.ray, 'The ray finds it'}, {PickingWhatShows.colors.gpu, 'The GPU finds it'}, {PickingWhatShows.colors.both, 'Both find it'}})
    self:frame({
        hint = 'Point through a hole of the grille: the ray stops at its triangles, and the GPU finds the ball that the hole shows. The plinth keeps no triangles for rays, so the GPU alone finds it.',
        act = 'Pick what you point at',
        code = PickingWhatShows.code,
        controls = {
            ui.toggle{id = 'sweep', text = 'Sweep by itself', checked = true, onChange = function(event) self.sweeping = event.checked end},
            ui.toggle{id = 'bend', text = 'Bend the stalk', checked = true, onChange = function(event) self.still = not event.checked end},
        },
        focus = 'sweep',
    })
end

-- Adds an instance that a pick may find under a name. A batch adds the number of the copy to its name.
function PickingWhatShows:subject(name, instance, options)
    self.subjects[#self.subjects + 1] = {name = name, instance = instance, part = options and options.part, copies = options and options.copies}
end

-- A solid stalk with a round tip, whose rings follow the two bones around their height, and the skin that bends it.
function PickingWhatShows:buildStalk()
    local height = PickingWhatShows.bones * PickingWhatShows.boneLength
    local foot, tip = PickingWhatShows.footRadius, PickingWhatShows.tipRadius
    local profile = {m.vec2(0, 0)}
    for ring = 0, 24 do
        local share = ring / 24
        profile[#profile + 1] = m.vec2(foot + (tip - foot) * share, height * share)
    end
    for ring = 1, 8 do
        local angle = ring / 8 * math.pi / 2
        profile[#profile + 1] = m.vec2(math.max(math.cos(angle) * tip, 0), height + math.sin(angle) * tip)
    end
    local data = graphics3d.primitives.lathe(profile, {segments = 40})
    local positions = data:attribute('position')
    local joints, weights = {}, {}
    for index, position in ipairs(positions) do
        local along = position.y / PickingWhatShows.boneLength
        local lower = m.clamp(math.floor(along), 0, PickingWhatShows.bones - 2)
        local upper = m.clamp(along - lower, 0, 1)
        joints[index] = {lower, lower + 1, 0, 0}
        weights[index] = m.vec4(1 - upper, upper, 0, 0)
    end
    local mesh = graphics3d.newMesh({positions = positions, normals = data:attribute('normal'), indices = data:indices(), joints = joints, weights = weights, pickable = true})

    local bones, bound = {}, {}
    for bone = 1, PickingWhatShows.bones do
        bones[bone] = {name = 'Bone' .. bone, parent = bone > 1 and bone - 1 or nil, position = {0, bone > 1 and PickingWhatShows.boneLength or 0, 0}}
        bound[bone] = {bone = bone, inverseBindMatrix = m.compose({0, -(bone - 1) * PickingWhatShows.boneLength, 0})}
    end
    local skeleton = animation3d.newSkeleton(bones)
    self.skin = animation3d.newSkin(skeleton, bound)
    self.pose = animation3d.newPose(skeleton)
    self.stalk = self.world:add({mesh = mesh, materials = {self:material('soft')}, transform = m.compose(PickingWhatShows.stalkPoint)})
    self:subject('the stalk', self.stalk)
    self:bend(0)
end

function PickingWhatShows:buildBalls()
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = PickingWhatShows.ballRadius, widthSegments = 48, heightSegments = 24}), {pickable = true})
    local places = collections.newFloatBuffer(16 * #PickingWhatShows.balls)
    for index, place in ipairs(PickingWhatShows.balls) do
        local base = (index - 1) * 16
        places[base + 1], places[base + 6], places[base + 11], places[base + 16] = 1, 1, 1, 1
        places[base + 13], places[base + 14], places[base + 15] = place.x, place.y, place.z
    end
    local balls = self.world:add({mesh = ball, materials = {self:material('body')}})
    self.world:setBatch(balls, places)
    self:subject('ball', balls, {copies = true})
end

-- A plate whose picture cuts four holes, in a wooden frame on two feet, with a ball behind it.
function PickingWhatShows:buildGrille()
    local size = 256
    local image = graphics.newImage(size, size, {r = 1, g = 1, b = 1, a = 1})
    local step = 2 / size
    for row = 0, size - 1 do
        for column = 0, size - 1 do
            local x = math.abs((column + 0.5) * step - 1) - PickingWhatShows.holeCenter
            local y = math.abs((row + 0.5) * step - 1) - PickingWhatShows.holeCenter
            local cover = m.clamp((math.sqrt(x * x + y * y) - PickingWhatShows.holeRadius) / step + 0.5, 0, 1)
            image:setPixel(column, row, {r = 1, g = 1, b = 1, a = cover})
        end
    end
    local metal = graphics3d.newMaterial({baseColor = Stage3D.palette.metal.color, baseColorTexture = graphics.newTexture(image, {filter = 'linear', mipmaps = true}), roughness = 0.45, metallic = 0.4, alphaMode = 'mask', doubleSided = true})
    local side, middle = PickingWhatShows.grilleSide, PickingWhatShows.grillePoint
    local plate = graphics3d.newMesh(graphics3d.primitives.quad({size = m.vec2(side, side)}), {pickable = true})
    self:subject('the grille', self.world:add({mesh = plate, materials = {metal}, transform = m.compose(middle)}))

    local bar = 0.06
    local upright = graphics3d.primitives.roundedBox({size = m.vec3(bar, middle.y + side / 2 + bar, 0.09), radius = 0.02, segments = 4})
    local across = graphics3d.primitives.roundedBox({size = m.vec3(side, bar, 0.07), radius = 0.02, segments = 4})
    local top, low = side / 2 + bar / 2, -side / 2
    local frame = graphics3d.meshTools.merge({
        {mesh = upright, transform = m.compose({-top, (top - middle.y + bar / 2) / 2, 0})},
        {mesh = upright, transform = m.compose({top, (top - middle.y + bar / 2) / 2, 0})},
        {mesh = across, transform = m.compose({0, top, 0})},
        {mesh = across, transform = m.compose({0, low, 0})},
    })
    self:subject('the frame', self.world:add({mesh = graphics3d.newMesh(frame, {pickable = true}), materials = {self:material('wood')}, transform = m.compose(middle)}))
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = PickingWhatShows.hiddenRadius, widthSegments = 64, heightSegments = 32}), {pickable = true})
    self:subject('the red ball', self.world:add({mesh = ball, materials = {self:material('bad')}, transform = m.compose(PickingWhatShows.hiddenBall)}))
end

-- A picture on a post, which turns to the camera, and which the rays that name the camera meet turned the same way.
function PickingWhatShows:buildCoin()
    local place, height = PickingWhatShows.postPoint, PickingWhatShows.postHeight
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.09, height = height}), {pickable = true})
    self:subject('the post', self.world:add({mesh = post, materials = {self:material('wood')}, transform = m.compose({place.x, height / 2, place.z})}))
    self.coin = self.world:addSprite({texture = assets.texture('physics-2d/coin.png', {filter = 'linear', mipmaps = true}), pivot = m.vec2(0.5, 1), pixelsPerMeter = PickingWhatShows.coinPixelsPerMeter, billboard = 'spherical', pickable = true, transform = m.compose({place.x, height, place.z})})
    self:subject('the coin', nil, {part = self.coin})
end

-- Bends the stalk by a wave that runs up its bones.
function PickingWhatShows:bend(time)
    for bone = 2, PickingWhatShows.bones do
        self.pose:setTransform(bone, m.transform3d({0, PickingWhatShows.boneLength, 0}, m.fromAxisAngle({0, 0, 1}, -0.14 + math.sin(time * 1.3 - bone * 0.3) * 0.09)))
    end
    self.pose:computeModelMatrices()
    self.stalk:setPose(self.skin, self.pose)
end

-- The middle of the last bone in the world, which the pose carries away from where the mesh was made.
function PickingWhatShows:stalkTip()
    local last = self.pose:modelMatrix(PickingWhatShows.bones)
    return PickingWhatShows.stalkPoint + last:apply(m.vec3(0, PickingWhatShows.boneLength / 2, 0))
end

-- The middle of the hole that shows the most of the ball behind the grille.
function PickingWhatShows:clearHole()
    local eye = self:eye().position
    local offset = PickingWhatShows.holeCenter * PickingWhatShows.grilleSide / 2
    local best, nearest = nil, math.huge
    for _, sign in ipairs({{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}) do
        local hole = PickingWhatShows.grillePoint + m.vec3(sign[1] * offset, sign[2] * offset, 0)
        local direction = (hole - eye):normalized()
        local toBall = PickingWhatShows.hiddenBall - eye
        local miss = (toBall - direction * toBall:dot(direction)):length()
        if miss < nearest then
            best, nearest = hole, miss
        end
    end
    return best
end

-- The name of what a ray or a pick found. The meshes without a name belong to the stage.
function PickingWhatShows:nameOf(found)
    if not found then
        return 'nothing'
    end
    for _, subject in ipairs(self.subjects) do
        if subject.part and subject.part == found.part or subject.instance and subject.instance == found.instance then
            return subject.copies and string.format('%s %d', subject.name, found.copy) or subject.name
        end
    end
    return 'the plinth'
end

-- A tap or the action button takes the pointer from its sweep and leaves it there.
function PickingWhatShows:act(ray)
    local x, y, depth = self:eye():project(ray:at(4))
    if depth > 0 then
        self.sweeping = false
        self:set('sweep', {checked = false})
        self.point = m.vec2(x, y)
    end
end

-- Moves the pointer from target to target, each where the camera shows it now, and counts the rounds.
function PickingWhatShows:sweep(dt)
    self.time = self.time + dt
    local span = PickingWhatShows.travel + PickingWhatShows.stay
    local step = math.floor(self.time / span)
    if step ~= self.step then
        self:check()
        self.step = step
        self.from = self.point
        self.rounds = step // #self.targets
    end
    self.target = self.targets[step % #self.targets + 1]
    local x, y = self:eye():project(self.target.at())
    local share = m.clamp((self.time - step * span) / PickingWhatShows.travel, 0, 1)
    self.point = (self.from or m.vec2(x, y)):lerp(m.vec2(x, y), share * share * (3 - 2 * share))
end

-- Casts the ray, which answers at once, and asks the GPU once it answered the pick before.
function PickingWhatShows:pick()
    local eye = self:eye()
    local x, y = self.point.x, self.point.y
    self.byRay = self.world:raycast(eye:ray(x, y), {camera = eye})
    if self.asking then
        return
    end
    self.asking = true
    local asked = self.count
    haylen.spawn(function()
        -- The harness hands this test only the taps that no control took, so the pick looks through the labels.
        local found, failure = graphics3d.pickAsync(self.world, eye, x, y, {throughUi = true, owner = self}):await()
        self.asking = false
        self.failure = failure
        self.byGpu = found
        self.waited = self.count - asked
    end, {owner = self})
end

-- Outlines what the ray, the GPU or both found, and tints the coin, whose picture has no silhouette of its own.
function PickingWhatShows:mark()
    local ray, gpu = self:nameOf(self.byRay), self:nameOf(self.byGpu)
    for _, subject in ipairs(self.subjects) do
        local byRay = self.byRay and (subject.part and subject.part == self.byRay.part or subject.instance and subject.instance == self.byRay.instance)
        local byGpu = self.byGpu and (subject.part and subject.part == self.byGpu.part or subject.instance and subject.instance == self.byGpu.instance)
        local mark = byRay and byGpu and 'both' or byRay and 'ray' or byGpu and 'gpu' or nil
        if mark ~= subject.mark then
            subject.mark = mark
            local color = PickingWhatShows.colors[mark]
            if subject.part then
                subject.part.color = color or '#FFFFFFFF'
            else
                subject.instance.outline = mark and {color = color, width = 4, hiddenOpacity = 1} or nil
            end
        end
    end
    local shown = self.byGpu or self.byRay
    Stage3D.showLabel(self.found, shown ~= nil)
    if shown then
        Stage3D.moveLabel(self.found, shown.point)
        Stage3D.setLabel(self.found, ray == gpu and string.format('Both find %s', ray) or string.format('The ray finds %s, the GPU %s', ray, gpu))
    end
    return ray, gpu
end

-- Settles, as the pointer leaves a target of the first round, whether both ways found what the target shows. The headless player draws nothing, so its GPU finds nothing.
function PickingWhatShows:check()
    if self.rounds > 0 or not self.target then
        return
    end
    local ray, gpu = self:nameOf(self.byRay), self:nameOf(self.byGpu)
    self.right.ray = self.right.ray + (ray == self.target.ray and 1 or 0)
    self.right.gpu = self.right.gpu + (gpu == self.target.gpu and 1 or 0)
    if self.target ~= self.targets[#self.targets] then
        return
    end
    self.results = self.results or Results(self.entry.code)
    local all = #self.targets
    self.results:set('rays', self.right.ray == all and 'pass' or 'fail', 'The rays find each surface in its pose', string.format('They found %d of %d.', self.right.ray, all))
    if haylen.platform == 'headless' then
        self.results:set('gpu', 'skip', 'The GPU finds what each pixel shows', 'The headless player draws nothing, so its picks find nothing.')
    else
        self.results:set('gpu', self.right.gpu == all and 'pass' or 'fail', 'The GPU finds what each pixel shows', self.failure or string.format('It found %d of %d.', self.right.gpu, all))
    end
end

-- The automatic run waits for the first round of the pointer.
function PickingWhatShows:hasPendingSteps()
    return self.sweeping and self.rounds < 1
end

function PickingWhatShows:update(dt)
    PickingWhatShows.super.update(self, dt)
    if not self.stage then
        return
    end
    self.count = self.count + 1
    if not self.still then
        self.bending = (self.bending or 0) + dt
        self:bend(self.bending)
    end
    if self.sweeping then
        self:sweep(dt)
    end
    self:pick()
    local ray, gpu = self:mark()
    if self.failure then
        self:status(self.failure)
        return
    end
    local near = self.byRay and string.format(' at %.2f m', self.byRay.distance) or ''
    local far = self.byGpu and string.format(' at %.2f m', self.byGpu.distance) or ''
    self:status(string.format('The ray finds %s%s, the GPU finds %s%s after %d frames', ray, near, gpu, far, self.waited or 0))
end

-- The pointer is a ring with a dot over the view.
function PickingWhatShows:draw()
    graphics2d.drawRing(self.point.x, self.point.y, 15, 5, '#FF241733', {layer = 30})
    graphics2d.drawRing(self.point.x, self.point.y, 14, 3, '#FFFFFFFF', {layer = 31})
    graphics2d.drawCircle(self.point.x, self.point.y, 3, '#FFFFFFFF', {layer = 31})
end

return PickingWhatShows
