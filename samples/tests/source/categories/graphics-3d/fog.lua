-- Fog: a stone hall whose roof is cut away, with dust in its air, where a low sun shines through three tall openings and draws a shaft of light through each one, a lamp on a beam draws its cone over a ball whose shadow falls through the air, and a brazier sends up smoke, a volume of fog with puffs that drift, which lights up where a shaft crosses it. The light of the sun is strong in the fog while its grid cuts shafts out of it, and weak where it glows in all of the air, so the hall reads either way. The person drags the lamp, sets the density of the fog and how fast it thins out with the height, takes the shadows and the lamps out of the fog or the shadows out of the lights, and lets the smoke drift, stand still, fill its volume evenly or go away, over the brazier or around the camera. A device without the grid of the fog says in the hint what it leaves out. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Fog = haylen.class('Fog', Stage3D)

-- The camera looks across the hall at the wall with the openings and down on the floor, so the shafts that come toward it lie side by side on the screen with dark air between them.
Fog.yaw = math.rad(50)
Fog.pitch = math.rad(24)

-- The inside of the hall in meters, the middles of its openings along the wall on the left, their width and the heights of their sill and their top.
Fog.hall = m.box3d({-4.5, 0, -3}, {4.5, 4.2, 3})
Fog.openings = {-2.1, 0, 2.1}
Fog.openingWidth = 0.7
Fog.sill = 1.5
Fog.top = 3.7
Fog.wall = 0.3

-- How far the hall that only casts its shadow goes on above, before and beside what shows, so no light comes over the walls into the air before the camera.
Fog.unseen = {height = 12, front = 16, right = 14}

-- The way of the sun, which falls half a meter for each meter that it goes to the right, and the height of the lamp with the part of the hall that it moves in.
Fog.sunDirection = m.vec3(1, -0.5, 0):normalized()
Fog.lampHeight = 3.3
Fog.lampRoom = m.box3d({1, 3.3, -2.2}, {3.8, 3.3, 1.6})

-- The middle of the ball under the lamp and its radius, close enough to the lamp for a shadow that fills half of the cone at the floor.
Fog.ball = m.vec3(2.6, 2.1, -1.2)
Fog.ballRadius = 0.4

-- How strongly the sun and the lamp shine in the fog: the sun as a shaft that the walls cut out of the air, or as a glow that fills all of it, which hides the hall unless it is weak.
Fog.shaftLight = 8
Fog.hazeLight = 0.2
Fog.coneLight = 28

-- The stones that cover the walls and the floor: how far they stand out, the joint between two of them and the tints that they take in turn.
Fog.relief = 0.02
Fog.joint = 0.02
Fog.wallTints = {'#FF8C8274', '#FF918677', '#FF877D6F'}
Fog.floorTints = {'#FF6E675D', '#FF736C61', '#FF696258'}

-- Where the brazier stands, in the way of the middle shaft and clear of the openings behind it.
Fog.brazier = m.vec3(-0.1, 0, 0)

-- The kinds of the smoke, each with the noise and the drift of its puffs, and the places that it takes, each with its size and its density.
Fog.smokeItems = {{id = 'drifting', text = 'Drifting puffs'}, {id = 'still', text = 'Still puffs'}, {id = 'even', text = 'Even'}, {id = 'none', text = 'None'}}
Fog.smokeNoise = {drifting = {noise = 0.9, velocity = m.vec3(0.15, 0.6, 0)}, still = {noise = 0.9, velocity = m.vec3(0, 0, 0)}, even = {noise = 0, velocity = m.vec3(0, 0, 0)}}
Fog.placeItems = {{id = 'brazier', text = 'Over the brazier'}, {id = 'camera', text = 'Around the camera'}}
Fog.places = {brazier = {size = m.vec3(1.8, 3, 1.8), density = 0.9}, camera = {size = m.vec3(4, 4, 4), density = 0.4}}

Fog.code = [[
world.fog = lighting3d.newFog({color = '#2A3038', density = 0.040, height = 0.5, heightFalloff = 0.00,
    scattering = 1, anisotropy = 0.5, backgroundOpacity = 0, volumetric = true, volumetricDistance = 60})
sun.fogIntensity, lamp.fogIntensity = 8, 28
local smoke = world:addFogVolume({shape = 'ellipsoid', size = m.vec3(1.8, 3.0, 1.8), density = 0.9, scattering = 0.2,
    noise = 0.9, noiseSize = 0.6, noiseVelocity = m.vec3(0.15, 0.6, 0)})
print(graphics3d.capabilities().features.volumetricFog.state)]]

function Fog:enter()
    self.features = graphics3d.capabilities().features
    self:look({bounds = Fog.hall, yaw = Fog.yaw, pitch = Fog.pitch})
    local world = self:renderWorld()
    self:buildHall(world)
    self:buildUnseenHall(world)
    self:light(world)
    self:addSmoke(world)

    -- The grid of the fog gathers the frames of the temporal antialiasing, which draws the edges of the shafts finer than its cells.
    local grid = self.features.volumetricFog.state == 'supported'
    self:eye().antialiasing = grid and 'temporal' or nil
    self:addHandle({id = 'lamp', text = 'Lamp', color = Test.warm, box = Fog.lampRoom, get = function() return self.lamp.position end, set = function(point)
        self:moveLamp(point)
        self:nameAir()
    end})
    self.shaftLabel = self:label({text = 'Shafts of the sun', at = m.vec3(-2.8, 1.7, 2.1), around = Fog.hall})
    self.shadowLabel = self:label({text = 'Shadow of the ball', at = m.vec3(2.75, 1, -0.9), around = Fog.hall})
    self:label({text = 'Smoke', at = m.vec3(Fog.brazier.x, 3.1, Fog.brazier.z), around = Fog.hall})
    self:frame({
        hint = self:describe(),
        controls = {
            ui.formField{label = 'Density of the fog', ui.slider{id = 'density', min = 0, max = 0.2, step = 0.01, value = self.fog.density, showValue = true, onChange = function(event) self:setFog('density', event.value) end}},
            ui.formField{label = 'Thins out with the height', ui.slider{id = 'heightFalloff', min = 0, max = 2, step = 0.1, value = self.fog.heightFalloff, showValue = true, onChange = function(event) self:setFog('heightFalloff', event.value) end}},
            ui.toggle{id = 'volumetric', text = 'Volumetric', checked = true, onChange = function(event) self:setFog('volumetric', event.checked) end},
            ui.toggle{id = 'shadows', text = 'Shadows of the lights', checked = true, onChange = function(event) self:castShadows(event.checked) end},
            ui.formField{label = 'Smoke', ui.stepper{id = 'smoke', items = Fog.smokeItems, selected = self.kind, wrap = true, onChange = function(event) self:chooseSmoke(event.selected, self.place) end}},
            ui.formField{label = 'Place of the smoke', ui.stepper{id = 'place', items = Fog.placeItems, selected = self.place, wrap = true, onChange = function(event) self:chooseSmoke(self.kind, event.selected) end}},
            ui.toggle{id = 'temporal', text = 'Temporal antialiasing', checked = grid, onChange = function(event) self:eye().antialiasing = event.checked and 'temporal' or nil end},
        },
    })
    self:balance()
end

-- Whether the grid of the fog cuts the light of the sun into shafts, which takes a device that runs it and the shadows of the lights.
function Fog:cutsShafts()
    return self.features.volumetricFog.state == 'supported' and self.fog.volumetric and self.sun.castsShadows
end

-- Gives the sun its light in the fog, by whether shafts show.
function Fog:balance()
    self.sun.fogIntensity = self:cutsShafts() and Fog.shaftLight or Fog.hazeLight
    self:nameAir()
    self:showCode()
end

-- Names the shafts and the shadow of the ball in the air while they show, the shadow only while the ball stands in the cone of the lamp.
function Fog:nameAir()
    local cut = self:cutsShafts()
    local lamp, ball = self.lamp.position, Fog.ball
    local reach = (lamp.y - ball.y) * math.tan(self.lamp.outerConeAngle)
    Stage3D.showLabel(self.shaftLabel, cut)
    Stage3D.showLabel(self.shadowLabel, cut and m.vec2(lamp.x - ball.x, lamp.z - ball.z):length() < reach)
end

-- The hint of what the fog shows, followed by what this device leaves out of the fog and of the volumes, in the words of the renderer.
function Fog:describe()
    local parts = {'The light of the sun and of the lamp shows in the dust of the air, and the walls and the ball cut their shadows out of it. Without "Volumetric" the fog keeps the glow of the sun alone, as bright behind the wall as before an opening, and without the shadows it fills the air the same way, so the test then gives the sun a weak light in the fog and the hall shows through a thin haze.'}
    for _, kind in ipairs({'volumetricFog', 'fogVolumes'}) do
        local support = self.features[kind]
        if support.state ~= 'supported' then
            parts[#parts + 1] = support.reason
        end
    end
    return table.concat(parts, ' ')
end

-- A block of a material between two corners.
function Fog:block(world, material, from, to, options)
    local size = to - from
    local instance = {mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = 0.03, segments = 3})), materials = {material}, transform = m.compose((from + to) * 0.5)}
    for key, value in pairs(options or {}) do
        instance[key] = value
    end
    return world:add(instance)
end

-- Lays stones over a face of a wall or of the floor, in rows whose joints stand half a stone aside of those of the row before. The table `face` takes its corner `from`, the directions `along` its rows, `up` its rows and `out` of the face, its `length` and `height` and the size of a `stone`, a `Vec2`.
function Fog:layStones(world, materials, face)
    local meshes = {}
    local rows = math.floor(face.height / face.stone.y + 0.5)
    local tall = face.height / rows
    for row = 0, rows - 1 do
        local start = row % 2 == 0 and 0 or -face.stone.x / 2
        local column = 0
        while start < face.length - 1e-3 do
            local from, to = math.max(start, 0), math.min(start + face.stone.x, face.length)
            local length = to - from
            local key = string.format('%.3f', length)
            meshes[key] = meshes[key] or graphics3d.newMesh(graphics3d.primitives.roundedBox({size = face.along * (length - Fog.joint) + face.up * (tall - Fog.joint) + face.out * (Fog.relief * 2), radius = 0.015, segments = 2}))
            local place = face.from + face.along * ((from + to) / 2) + face.up * ((row + 0.5) * tall)
            world:add({mesh = meshes[key], materials = {materials[(row * 2 + column) % #materials + 1]}, transform = m.compose(place), castsShadows = false})
            start = start + face.stone.x
            column = column + 1
        end
    end
end

-- The materials of the stones in their tints.
function Fog.stoneMaterials(tints, roughness)
    local materials = {}
    for index, tint in ipairs(tints) do
        materials[index] = graphics3d.newMaterial({baseColor = m.color(tint), roughness = roughness})
    end
    return materials
end

-- The floor, the wall at the back, the wall on the left with a bright pane in each opening, and the brazier with its embers.
function Fog:buildHall(world)
    local hall, thick = Fog.hall, Fog.wall
    local stone = graphics3d.newMaterial({baseColor = m.color('#FF8C8274'), roughness = 0.9})
    local paving = graphics3d.newMaterial({baseColor = m.color('#FF6E675D'), roughness = 0.85})
    local left, right, back, front = hall.min.x - thick, hall.max.x, hall.min.z, hall.max.z
    self:block(world, paving, m.vec3(left, -thick, back - thick), m.vec3(right, 0, front))
    self:block(world, stone, m.vec3(left, 0, back - thick), m.vec3(right, hall.max.y, back))
    self:block(world, stone, m.vec3(left, 0, back), m.vec3(hall.min.x, Fog.sill, front))
    self:block(world, stone, m.vec3(left, Fog.top, back), m.vec3(hall.min.x, hall.max.y, front))

    local x, y, z = m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(0, 0, 1)
    local walls, ground = Fog.stoneMaterials(Fog.wallTints, 0.9), Fog.stoneMaterials(Fog.floorTints, 0.85)
    local corner, block = m.vec3(hall.min.x, 0, back), m.vec2(1.2, 0.52)
    self:layStones(world, ground, {from = corner, along = x, up = z, out = y, length = right - hall.min.x, height = front - back, stone = m.vec2(1.5, 1)})
    self:layStones(world, walls, {from = corner, along = x, up = y, out = z, length = right - hall.min.x, height = hall.max.y, stone = block})
    self:layStones(world, walls, {from = corner, along = z, up = y, out = x, length = front - back, height = Fog.sill, stone = block})
    self:layStones(world, walls, {from = m.vec3(hall.min.x, Fog.top, back), along = z, up = y, out = x, length = front - back, height = hall.max.y - Fog.top, stone = block})

    -- The stone between the openings runs from the end of one to the start of the next, and the panes let the sun through.
    local daylight = graphics3d.newMaterial({model = 'unlit', baseColor = m.color(1.5, 1.42, 1.3), doubleSided = true})
    local half = Fog.openingWidth / 2
    local from = back
    for _, middle in ipairs(Fog.openings) do
        self:block(world, stone, m.vec3(left, Fog.sill, from), m.vec3(hall.min.x, Fog.top, middle - half))
        self:layStones(world, walls, {from = m.vec3(hall.min.x, Fog.sill, from), along = z, up = y, out = x, length = middle - half - from, height = Fog.top - Fog.sill, stone = block})
        self:block(world, daylight, m.vec3(left + 0.04, Fog.sill, middle - half), m.vec3(left + 0.1, Fog.top, middle + half), {castsShadows = false})
        from = middle + half
    end
    self:block(world, stone, m.vec3(left, Fog.sill, from), m.vec3(hall.min.x, Fog.top, front))
    self:layStones(world, walls, {from = m.vec3(hall.min.x, Fog.sill, from), along = z, up = y, out = x, length = front - from, height = Fog.top - Fog.sill, stone = block})

    -- The bowl of the brazier stands on a foot, and its embers glow.
    local primitives = graphics3d.primitives
    local at, iron = Fog.brazier, self:material('rubber')
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.12, bottomRadius = 0.3, height = 0.4})), materials = {iron}, transform = m.compose(at + m.vec3(0, 0.2, 0))})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.5, bottomRadius = 0.2, height = 0.3})), materials = {iron}, transform = m.compose(at + m.vec3(0, 0.55, 0))})
    local embers = graphics3d.newMaterial({baseColor = m.color('#FF3A1408'), roughness = 1, emissiveColor = m.color('#FFFF6A1E'), emissiveStrength = 5})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.42})), materials = {embers}, transform = m.compose(at + m.vec3(0, 0.68, 0), nil, {1, 0.25, 1}), castsShadows = false})
end

-- The rest of the hall, which the cut takes away from the view: it still casts its shadow, so the only light that comes in is the one of the openings.
function Fog:buildUnseenHall(world)
    local hall, thick, unseen = Fog.hall, Fog.wall, Fog.unseen
    local stone = self:material('stone')
    local left, back = hall.min.x - thick, hall.min.z - thick
    self:block(world, stone, m.vec3(left, hall.max.y - thick, back), m.vec3(hall.min.x, unseen.height, unseen.front), {shadowOnly = true})
    self:block(world, stone, m.vec3(left, 0, hall.max.z - thick), m.vec3(hall.min.x, hall.max.y, unseen.front), {shadowOnly = true})
    self:block(world, stone, m.vec3(left, unseen.height, back), m.vec3(unseen.right, unseen.height + thick, unseen.front), {shadowOnly = true})
end

-- A sun behind the wall on the left, a cool sky that lets the walls read beside the warm light, and a lamp that slides along a beam over a ball on a thin stand. The lights shine stronger in the fog than on the stone, so the shafts read beside the bright patches on the floor.
function Fog:light(world)
    local pane = self.orbit.panes[1]
    pane.sky.color = {r = 0.62, g = 0.76, b = 1, a = 1}
    pane.sky.groundColor = {r = 0.5, g = 0.55, b = 0.65, a = 1}
    pane.sky.intensity = 9
    self.sun = pane.sun
    self.sun.direction = Fog.sunDirection
    self.sun.color = {r = 1, g = 0.88, b = 0.7, a = 1}
    self.sun.intensity = 36
    self.lamp = world:addLight({type = 'spot', color = {r = 1, g = 0.72, b = 0.4, a = 1}, intensity = 60, position = m.vec3(2.6, Fog.lampHeight, -1.2), direction = m.vec3(0, -1, 0), range = 8, outerConeAngle = 0.62, innerConeAngle = 0.58, castsShadows = true, fogIntensity = Fog.coneLight})

    local primitives = graphics3d.primitives
    local ball, radius, iron = Fog.ball, Fog.ballRadius, self:material('rubber')
    local pole = ball.y - radius + 0.02
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.26, bottomRadius = 0.3, height = 0.08})), materials = {iron}, transform = m.compose({ball.x, 0.04, ball.z})})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.04, bottomRadius = 0.04, height = pole, radialSegments = 16})), materials = {iron}, transform = m.compose({ball.x, pole / 2, ball.z})})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = radius, widthSegments = 48, heightSegments = 24})), materials = {self:material('body')}, transform = m.compose(ball)})
    self.beam = world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(9, 0.18, 0.18), radius = 0.03, segments = 3})), materials = {self:material('wood')}})
    self.cord = world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.02, bottomRadius = 0.02, height = 0.5, radialSegments = 12})), materials = {self:material('rubber')}})
    self.shade = world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.08, bottomRadius = 0.34, height = 0.26, capped = false})), materials = {self:material('metal', {doubleSided = true})}, castsShadows = false})
    self:moveLamp(self.lamp.position)

    self.fog = lighting3d.newFog({color = '#2A3038', density = 0.04, height = 0.5, scattering = 1, anisotropy = 0.5, backgroundOpacity = 0, volumetric = true, volumetricDistance = 60})
    world.fog = self.fog
end

-- The lamp hangs from the beam, which follows it to the front and the back while the cord slides along it.
function Fog:moveLamp(point)
    self.lamp.position = m.vec3(point.x, Fog.lampHeight, point.z)
    self.beam.transform = m.compose({0, 4.05, point.z})
    self.cord.transform = m.compose({point.x, 3.75, point.z})
    self.shade.transform = m.compose({point.x, 3.43, point.z})
end

function Fog:setFog(key, value)
    self.fog[key] = value
    self:balance()
end

function Fog:castShadows(casts)
    self.sun.castsShadows = casts
    self.lamp.castsShadows = casts
    self:balance()
end

-- The color of the smoke is the light that it shows without a lamp, so it reads on a device whose volumes glow around the sun alone.
function Fog:addSmoke(world)
    self.smoke = world:addFogVolume({shape = 'ellipsoid', color = '#C8CCD4', fadeDistance = 0.8, scattering = 0.2, tint = '#FFF2E0', anisotropy = 0.2, noiseSize = 0.6})
    self:chooseSmoke('drifting', 'brazier')
end

function Fog:chooseSmoke(kind, place)
    self.kind, self.place = kind, place
    local smoke, puffs, spot = self.smoke, Fog.smokeNoise[kind], Fog.places[place]
    smoke.visible = puffs ~= nil
    smoke.size = spot.size
    smoke.density = spot.density
    if puffs then
        smoke.noise = puffs.noise
        smoke.noiseVelocity = puffs.velocity
    end
    self:placeSmoke()
    self:showCode()
end

-- The smoke rises from the embers, or lies around the camera wherever the person turns it.
function Fog:placeSmoke()
    local around = self.place == 'camera'
    self.smoke.position = around and self:eye().position or Fog.brazier + m.vec3(0, 0.7 + self.smoke.size.y / 2, 0)
end

-- The card shows the fog and the smoke on screen.
function Fog:showCode()
    local fog, smoke = self.fog, self.smoke
    local size, drift = smoke.size, smoke.noiseVelocity
    local lines = {
        string.format("world.fog = lighting3d.newFog({color = '#2A3038', density = %.3f, height = 0.5, heightFalloff = %.2f,", fog.density, fog.heightFalloff),
        string.format('    scattering = 1, anisotropy = 0.5, backgroundOpacity = 0, volumetric = %s, volumetricDistance = 60})', fog.volumetric),
        string.format('sun.fogIntensity, lamp.fogIntensity = %g, %g', self.sun.fogIntensity, self.lamp.fogIntensity),
    }
    if smoke.visible then
        lines[#lines + 1] = string.format("local smoke = world:addFogVolume({shape = 'ellipsoid', size = m.vec3(%.1f, %.1f, %.1f), density = %.1f, scattering = 0.2,", size.x, size.y, size.z, smoke.density)
        lines[#lines + 1] = string.format('    noise = %.1f, noiseSize = 0.6, noiseVelocity = m.vec3(%.2f, %.2f, %.2f)})', smoke.noise, drift.x, drift.y, drift.z)
    end
    lines[#lines + 1] = 'print(graphics3d.capabilities().features.volumetricFog.state)'
    self:setCode(table.concat(lines, '\n'))
end

function Fog:update(dt)
    Fog.super.update(self, dt)
    if self.place == 'camera' then
        self:placeSmoke()
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Shadows and lamps in the fog %s, volumes of fog %d, passes %d', self.features.volumetricFog.state, rendering.fogVolumes3D or 0, rendering.passes or 0))
end

return Fog
