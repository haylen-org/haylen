-- Sky of a day: a bay between two headlands seen from a pier that looks west, under a sky that the air works out from the sun and the moon of the world, with stars at night, a mirror ball and a white ball that show what light the sky gives, while the person moves the hour, the day of the year, the place and the age of the moon, lets the day run, thickens the air, lifts the bay toward the edge of the air, and lays clouds in the wind over it, flat or with a body, which a plane shows from above and from inside.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')
local shapes = require('categories.graphics-3d.shapes')

local Atmosphere = haylen.class('Atmosphere', Test)

-- The airs of the stepper, and the keys that each one changes from the clear air of the Earth.
Atmosphere.airs = {{id = 'clear', text = 'Clear'}, {id = 'hazy', text = 'Hazy'}, {id = 'dusty', text = 'Dusty planet'}}
Atmosphere.airKeys = {
    clear = {},
    hazy = {hazeDensity = 6},
    dusty = {airScattering = m.vec3(19.9e-6, 13.6e-6, 5.8e-6), hazeDensity = 6, ozoneDensity = 0, groundColor = '#8C5A3C', planetRadius = 3390000},
}

-- The skies of clouds of the stepper, and the layers of each from the first one, which throws its shadow on the bay and takes the coverage, the thickness and the erosion of the sliders.
Atmosphere.weathers = {{id = 'none', text = 'No clouds'}, {id = 'fair', text = 'Fair weather'}, {id = 'veil', text = 'Fair weather under a veil'}, {id = 'towers', text = 'Clouds with a body'}, {id = 'storm', text = 'Storm'}}
Atmosphere.cloudLayers = {
    none = {},
    fair = {{coverage = 0.4, density = 8, height = 1500, size = 1200}},
    veil = {{coverage = 0.4, density = 8, height = 1500, size = 1200}, {coverage = 0.55, density = 1.2, height = 7000, size = 5000}},
    towers = {{coverage = 0.45, density = 24, height = 1400, thickness = 2000, size = 3000}, {coverage = 0.4, density = 1, height = 8000, size = 6000}},
    storm = {{coverage = 0.95, density = 26, height = 900, size = 2200, color = '#FFC4C8D0'}},
}

-- How finely the clouds with a body march: as the quality of the device sets it, or with the values of the picked detail in its place.
Atmosphere.details = {{id = 'device', text = 'As the device sets it'}, {id = 'flat', text = 'Flat form'}, {id = 'coarse', text = 'A quarter of the size, 32 steps'}, {id = 'fine', text = 'Half the size, 64 steps'}}
Atmosphere.cloudQuality = {
    flat = {volumes = false},
    coarse = {volumes = true, resolution = 0.25, steps = 32, lightSteps = 3},
    fine = {volumes = true, resolution = 0.5, steps = 64, lightSteps = 6},
}

-- Where the camera looks from: the pier, a plane inside the clouds with a body, and a plane far over the clouds that looks down at the horizon, whose far plane leaves out the bay under it. Each seat has its meters over the pier and its pitch in degrees.
Atmosphere.seats = {{id = 'pier', text = 'The pier'}, {id = 'inside', text = 'A plane at 2 km'}, {id = 'plane', text = 'A plane at 4 km'}}
Atmosphere.outlooks = {pier = {up = 0, pitch = 9}, inside = {up = 2000, pitch = 3}, plane = {up = 4000, pitch = -12}}

-- How far the bay lies above the sea level of its air, in kilometers.
Atmosphere.altitudes = {{id = '0', text = 'Sea level'}, {id = '4', text = '4 km'}, {id = '12', text = '12 km'}, {id = '40', text = '40 km'}}

-- Where the person stands on the pier, how far the sea reaches from there and the cells around each ring of the sea, which the water reads to fade out the waves that its cells are too coarse for.
Atmosphere.eyeAt = m.vec3(0, 2.5, 10)
Atmosphere.reach = 900
Atmosphere.segments = 96

-- The days of the year of the stepper, by the first of January as day 1.
Atmosphere.days = {{id = '80', text = 'March 21'}, {id = '172', text = 'June 21'}, {id = '266', text = 'September 23'}, {id = '355', text = 'December 21'}}

-- The page opens an hour before the sun of March sets beside the lighthouse, under a young moon, at a place 40 degrees north. The north lies to the right, so the sun sets over the open sea.
Atmosphere.start = {hour = 17, day = 80, latitude = 40, moonAge = 1.5}

-- The seconds of a day that runs.
Atmosphere.dayLength = 60

-- The lighthouse stands on a rock between the headlands, as parts from the bottom to the top with their paint, the glow of the lamp and their heights in meters.
Atmosphere.rockAt = m.vec3(8, 0, -78)
Atmosphere.tower = {
    {bottom = 1.7, top = 1.5, height = 3, paint = '#FFF4F0E8'},
    {bottom = 1.5, top = 1.3, height = 3, paint = '#FFE0483C'},
    {bottom = 1.3, top = 1.1, height = 3, paint = '#FFF4F0E8'},
    {bottom = 1.65, top = 1.65, height = 0.25, paint = '#FF3A4150'},
    {bottom = 0.8, top = 0.8, height = 1.3, paint = '#FFFFD27A', glow = 3},
    {bottom = 1.1, top = 0.05, height = 0.9, paint = '#FFE0483C'},
}

function Atmosphere:enter()
    local start = Atmosphere.start
    self.air, self.altitude, self.dims = 'clear', 0, true
    self.weather, self.coverage, self.wind = 'none', 0.4, 10
    self.thickness, self.erosion, self.deviceClouds = 0, 0.5, graphics3d.quality().clouds
    self.world = graphics3d.renderWorld(scene.world(self))
    self.sky = lighting3d.newEnvironment({sky = 'atmosphere'})

    local tree = nodes3d.tree(scene.world(self))
    self.sun = tree:add({name = 'Sun'})
    self.sunLight = self.sun:addComponent('light3d', {skyBody = 'sun', color = '#FFFAF2', intensity = 10, castsShadows = true})
    self.moon = tree:add({name = 'Moon'})
    self.moonLight = self.moon:addComponent('light3d', {skyBody = 'moon', color = '#CCE0FF', intensity = 0.04, castsShadows = false})
    self.night = false
    local sky = tree:add({name = 'Sky'})
    graphics3d.setEnvironment(sky:addComponent('environment3d'), self.sky)
    self.clock = sky:addComponent('timeOfDay3d', {hour = start.hour, day = start.day, latitude = math.rad(start.latitude), north = math.rad(90), moonAge = start.moonAge})

    self:buildLand()
    self:buildSea()
    self:buildLighthouse()
    self:buildPier()

    self.eye = graphics3d.newCamera({farPlane = 2000, clear = 'environment', antialiasing = 'temporal', autoExposure = {maxStops = 4.5}, post = {effects = {'bloom'}}})
    self:sit('pier')
    self:frame({
        hint = 'One hour moves the sun, the moon and the stars together. A low sun shines through more air, which turns it red, and the balls, the water and the hills follow. The age of the moon sets its phase and when it rises. From high above the sea the sky turns dark, since little air is left over it. Clouds dim the sun and throw their shadows on the bay, a low sun lights them from the side and from below, and from the plane at 4 km they lie under the camera up to the horizon. Clouds with a thickness stand in the air, so the plane at 2 km flies through them.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Hour of the day', ui.slider{id = 'hour', min = 0, max = 24, step = 0.1, decimals = 1, value = start.hour, showValue = true, onChange = function(event) self:setClock('hour', event.value) end}},
            ui.formField{label = 'Day of the year', ui.stepper{id = 'day', items = Atmosphere.days, selected = tostring(start.day), onChange = function(event) self:setClock('day', tonumber(event.selected)) end}},
            ui.formField{label = 'Latitude in degrees', ui.slider{id = 'latitude', min = -80, max = 80, step = 1, decimals = 0, value = start.latitude, showValue = true, onChange = function(event) self:setClock('latitude', math.rad(event.value)) end}},
            ui.formField{label = 'Age of the moon in days', ui.slider{id = 'moonAge', min = 0, max = 29.5, step = 0.5, decimals = 1, value = start.moonAge, showValue = true, onChange = function(event) self:setClock('moonAge', event.value) end}},
            ui.row{gap = 12, wrap = true,
                ui.toggle{id = 'run', text = 'The day runs', checked = false, onChange = function(event) self:setClock('dayLength', event.checked and Atmosphere.dayLength or 0) end},
                ui.toggle{id = 'moon', text = 'Moon', checked = true, onChange = function(event) self.moonLight:set('visible', event.checked) end},
                ui.toggle{id = 'phases', text = 'Phases of the moon', checked = true, onChange = function(event) self:breathe({phases = event.checked}) end},
                ui.toggle{id = 'stars', text = 'Stars', checked = true, onChange = function(event) self:showStars(event.checked) end},
                ui.toggle{id = 'dims', text = 'The air dims the lights', checked = true, onChange = function(event) self:breathe({dims = event.checked}) end},
            },
            ui.formField{label = 'Air', ui.stepper{id = 'air', items = Atmosphere.airs, selected = 'clear', onChange = function(event) self:breathe({air = event.selected}) end}},
            ui.formField{label = 'Height of the bay', ui.stepper{id = 'altitude', items = Atmosphere.altitudes, selected = '0', onChange = function(event) self:breathe({altitude = tonumber(event.selected)}) end}},
            ui.formField{label = 'Clouds', ui.stepper{id = 'weather', items = Atmosphere.weathers, selected = 'none', onChange = function(event) self:cover({weather = event.selected}) end}},
            ui.formField{label = 'Share of the sky under the first clouds', ui.slider{id = 'coverage', min = 0, max = 1, step = 0.05, decimals = 2, value = self.coverage, showValue = true, onChange = function(event) self:cover({coverage = event.value}) end}},
            ui.formField{label = 'Thickness of the first clouds in meters', ui.slider{id = 'thickness', min = 0, max = 4000, step = 100, decimals = 0, value = self.thickness, showValue = true, onChange = function(event) self:cover({thickness = event.value}) end}},
            ui.formField{label = 'How much their edges fray', ui.slider{id = 'erosion', min = 0, max = 1, step = 0.05, decimals = 2, value = self.erosion, showValue = true, onChange = function(event) self:cover({erosion = event.value}) end}},
            ui.formField{label = 'Detail of clouds with a body', ui.stepper{id = 'detail', items = Atmosphere.details, selected = 'device', onChange = function(event) self:refine(event.selected) end}},
            ui.formField{label = 'Wind in meters per second', ui.slider{id = 'wind', min = 0, max = 60, step = 1, decimals = 0, value = self.wind, showValue = true, onChange = function(event) self:cover({wind = event.value}) end}},
            ui.formField{label = 'Seen from', ui.stepper{id = 'seat', items = Atmosphere.seats, selected = 'pier', onChange = function(event) self:sit(event.selected) end}},
        },
        focus = 'hour',
    })
end

-- How high a light stands over the horizon in degrees, by where its node shines.
function Atmosphere.heightOf(node)
    return -math.deg(math.asin(m.clamp(node.worldRotation:rotate(m.forward()).y, -1, 1)))
end

function Atmosphere:setClock(key, value)
    self.clock:set(key, value)
    self:setCode(self:source())
end

function Atmosphere:showStars(visible)
    self.sky.starIntensity = visible and 1 or 0
    self:setCode(self:source())
end

-- Gives the sky the air, the height of the bay, the phases of the moon and the dimming that the controls picked, where the sea level lies as far under the bay as the bay stands high.
function Atmosphere:breathe(change)
    self.air = change.air or self.air
    self.altitude = change.altitude or self.altitude
    if change.dims ~= nil then
        self.dims = change.dims
    end
    if change.phases ~= nil then
        self.alwaysFull = not change.phases
    end

    local keys = {seaLevel = -1000 * self.altitude, dimsLights = self.dims, moonPhases = not self.alwaysFull}
    for key, value in pairs(Atmosphere.airKeys[self.air]) do
        keys[key] = value
    end
    self.sky.atmosphere = keys
    self:setCode(self:source())
end

-- Lays the clouds that the controls picked over the bay, where a new kind of weather brings its own coverage and thickness. The wind blows from the sea on the left, and the second layer moves twice as fast as the first.
function Atmosphere:cover(change)
    if change.weather then
        self.weather = change.weather
        local first = Atmosphere.cloudLayers[self.weather][1]
        self.coverage = first and first.coverage or self.coverage
        self.thickness = first and first.thickness or 0
        self:set('coverage', {value = self.coverage})
        self:set('thickness', {value = self.thickness})
    end
    self.coverage = change.coverage or self.coverage
    self.thickness = change.thickness or self.thickness
    self.erosion = change.erosion or self.erosion
    self.wind = change.wind or self.wind

    local layers = {}
    for index, layer in ipairs(Atmosphere.cloudLayers[self.weather]) do
        layers[index] = {
            coverage = index == 1 and self.coverage or layer.coverage,
            density = layer.density,
            height = layer.height,
            thickness = index == 1 and self.thickness or 0,
            erosion = self.erosion,
            size = layer.size,
            color = layer.color,
            wind = m.vec2(self.wind * index, 0.3 * self.wind),
        }
    end
    self.sky.clouds = #layers > 0 and layers or nil
    self:setCode(self:source())
end

-- Sets how finely the clouds with a body march, for every view of the app until the page ends.
function Atmosphere:refine(id)
    graphics3d.setQualityAsync({clouds = Atmosphere.cloudQuality[id] or self.deviceClouds})
end

-- Takes the camera to a seat, which looks at the place where the sun of March sets.
function Atmosphere:sit(id)
    local outlook = Atmosphere.outlooks[id]
    local position, pitch = Atmosphere.eyeAt + m.vec3(0, outlook.up, 0), math.rad(outlook.pitch)
    self.eye.position = position
    self.eye:lookAt(position + m.vec3(0, math.sin(pitch), -math.cos(pitch)))
    self.eye:cut()
end

-- The headlands: how far the shore lies from the pier at an angle from the open sea, which leaves the sea open in the middle and comes closer to the sides.
function Atmosphere.shore(angle)
    local degrees = math.abs(math.deg(angle))
    return 34 + 130 * (1 - m.smoothstep(30, 80, degrees)) + 1600 * (1 - m.smoothstep(17, 25, degrees))
end

-- The height of the ground at a place, a floor that sinks under the sea before the shore and hills of noise behind it.
function Atmosphere.ground(noise, x, z)
    local eye = Atmosphere.eyeAt
    local away = math.sqrt((x - eye.x) ^ 2 + (z - eye.z) ^ 2)
    local past = away - Atmosphere.shore(math.atan(x - eye.x, eye.z - z)) + 8 * noise:fractal(x / 40, z / 40, {octaves = 3})
    if past < 0 then
        return math.max(-5, past * 0.12)
    end
    local hills = 20 + 26 * noise:fractal(x / 130, z / 130, {octaves = 5})
    return past * 0.05 / (1 + past * 0.02) + math.max(0, hills) * m.smoothstep(4, 110, past)
end

-- A mesh of the ground on rings around a middle, from the angle `first` to the angle `last` from the open sea, whose heights and colors two functions give.
function Atmosphere.rings(options)
    local positions, colors, indices = {}, {}, {}
    local columns = options.segments + 1
    for _, radius in ipairs(options.radii) do
        for column = 0, options.segments do
            local angle = m.lerp(options.first, options.last, column / options.segments)
            local x, z = options.middle.x + math.sin(angle) * radius, options.middle.z - math.cos(angle) * radius
            local height = options.height(x, z)
            positions[#positions + 1] = m.vec3(x, height, z)
            colors[#colors + 1] = options.color(x, z, height)
        end
    end

    for ring = 0, #options.radii - 2 do
        for column = 0, options.segments - 1 do
            local inner = ring * columns + column + 1
            local outer = inner + columns
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = inner, inner + 1, outer + 1
            indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = inner, outer + 1, outer
        end
    end
    return graphics3d.newMesh({positions = positions, colors = colors, indices = indices, generateNormals = math.pi})
end

-- The headlands, with sand at the shore, grass over it and rock where the hills stand high, and pines on their grass.
function Atmosphere:buildLand()
    local noise = m.noise2d(11)
    local sand, grass, rock = m.color(0.42, 0.34, 0.21), m.color(0.085, 0.13, 0.04), m.color(0.2, 0.185, 0.165)
    local height = function(x, z) return Atmosphere.ground(noise, x, z) end
    local color = function(x, z, up)
        local patch = noise:fractal(x / 18, z / 18, {octaves = 3})
        local green = sand:lerp(grass, m.smoothstep(0.6, 1.8, up + patch))
        return green:lerp(rock, m.smoothstep(26, 38, up + 14 * patch))
    end

    local radii, radius = {}, 22
    while radius < 760 do
        radii[#radii + 1] = radius
        radius = radius * 1.035
    end
    local mesh = Atmosphere.rings({middle = Atmosphere.eyeAt, radii = radii, first = math.rad(-115), last = math.rad(115), segments = 130, height = height, color = color})
    self.world:add({mesh = mesh, materials = {graphics3d.newMaterial({roughness = 0.95})}})
    self:plantPines(height)
end

-- Pines on the grass of the headlands at random places, each turned and sized at random, whose crowns narrow in three tiers of few faces, since thousands of them stand far across the bay, too far for their shadows to tell.
function Atmosphere:plantPines(height)
    local random = m.random(5)
    local places = {}
    for _ = 1, 2600 do
        local side = random:range(0, 1) < 0.5 and -1 or 1
        local angle = side * math.rad(random:range(19, 95))
        local radius = Atmosphere.shore(angle) + random:range(12, 170)
        local x, z = Atmosphere.eyeAt.x + math.sin(angle) * radius, Atmosphere.eyeAt.z - math.cos(angle) * radius
        local up = height(x, z)
        if radius < 700 and up > 2 and up < 24 then
            places[#places + 1] = {x = x, y = up - 0.2, z = z, size = random:range(4, 8), turn = random:range(0, 2 * math.pi)}
        end
    end

    local copies = collections.newFloatBuffer(#places * 16)
    for index, place in ipairs(places) do
        local first = (index - 1) * 16
        local across, along = math.cos(place.turn) * place.size, math.sin(place.turn) * place.size
        copies[first + 1], copies[first + 3] = across, -along
        copies[first + 6] = place.size
        copies[first + 9], copies[first + 11] = along, across
        copies[first + 13], copies[first + 14], copies[first + 15], copies[first + 16] = place.x, place.y, place.z, 1
    end

    local crown = graphics3d.newMesh(graphics3d.primitives.lathe({m.vec2(0.23, 0.14), m.vec2(0.1, 0.44), m.vec2(0.18, 0.42), m.vec2(0.07, 0.7), m.vec2(0.12, 0.68), m.vec2(0, 1)}, {segments = 5}))
    local trunk = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.025, bottomRadius = 0.035, height = 0.4, radialSegments = 3, capped = false}))
    local needles = graphics3d.newMaterial({baseColor = m.color('#FF3F6B3A'), roughness = 0.9})
    local bark = graphics3d.newMaterial({baseColor = m.color('#FF6B4E36'), roughness = 0.95})
    self.world:setBatch(self.world:add({mesh = crown, materials = {needles}, castsShadows = false}), copies)
    self.world:setBatch(self.world:add({mesh = trunk, materials = {bark}, castsShadows = false}), copies)
end

-- A calm sea that mirrors the headlands, the lighthouse and the sky, on rings that reach the horizon.
function Atmosphere:buildSea()
    local surface = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})
    surface:set('water_color', {0.012, 0.07, 0.09, 0.94})
    surface:set('water_surface', {0.05, 0.2, 1.2, 0.35})
    surface:set('water_foam', {0.9, 0.95, 1, 0.9})
    surface:set('water_grid', {outdoors.nearest, 2 * math.pi / Atmosphere.segments, 0, 0})
    self.world:add({mesh = outdoors.disc(Atmosphere.eyeAt, Atmosphere.reach, Atmosphere.segments, {eye = Atmosphere.eyeAt.y}), materials = {surface}, castsShadows = false})
    local waves = m.gerstnerWaves3d({{direction = {0.3, 1}, wavelength = 11, amplitude = 0.07, steepness = 0.25}, {direction = {-0.6, 1}, wavelength = 5, amplitude = 0.025}})
    self.sea = self.world:addWater({material = surface, waves = waves, level = 0, reflections = 'planar'})
end

function Atmosphere:buildLighthouse()
    local noise = m.noise2d(4)
    local place = Atmosphere.rockAt
    local height = function(x, z)
        local away = math.sqrt((x - place.x) ^ 2 + (z - place.z) ^ 2)
        return 2.4 - 0.035 * away ^ 2 + m.smoothstep(2, 6, away) * 1.6 * noise:fractal(x / 3, z / 3, {octaves = 3})
    end
    local color = function() return m.color(0.17, 0.155, 0.14) end
    local radii = {}
    for ring = 0, 22 do
        radii[ring + 1] = 0.02 + ring * 0.6
    end
    local rock = Atmosphere.rings({middle = place, radii = radii, first = 0, last = 2 * math.pi, segments = 48, height = height, color = color})
    self.world:add({mesh = rock, materials = {graphics3d.newMaterial({roughness = 0.9})}})

    local bottom = 2.2
    for _, part in ipairs(Atmosphere.tower) do
        local mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = part.top, bottomRadius = part.bottom, height = part.height, radialSegments = 40}))
        local paint = m.color(part.paint)
        local material = graphics3d.newMaterial({baseColor = paint, roughness = 0.6, emissiveColor = part.glow and paint, emissiveStrength = part.glow})
        self.world:add({mesh = mesh, materials = {material}, transform = m.compose({place.x, bottom + part.height / 2, place.z})})
        bottom = bottom + part.height
    end
end

-- The pier under the eye, boards over two beams on posts, with a mirror ball and a white ball on stands: the mirror shows the sky itself, and the white ball the light that the sky and the sun give a surface.
function Atmosphere:buildPier()
    local wood = graphics3d.newMaterial({baseColor = m.color('#FF9A7B5A'), roughness = 0.85})
    local dark = graphics3d.newMaterial({baseColor = m.color('#FF6E543C'), roughness = 0.9})
    local random = m.random(3)
    local boards = 54
    local copies = collections.newFloatBuffer(boards * 16)
    for board = 0, boards - 1 do
        local first = board * 16
        copies[first + 1], copies[first + 6], copies[first + 11], copies[first + 16] = 1, 1, 1, 1
        copies[first + 13], copies[first + 14], copies[first + 15] = random:range(-0.04, 0.04), 0.86 + random:range(-0.008, 0.008), 13 - board * 0.32
    end
    local board = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(3.6, 0.08, 0.29), radius = 0.015, segments = 2}))
    self.world:setBatch(self.world:add({mesh = board, materials = {wood}}), copies)

    local beam = shapes.box(m.vec3(0.16, 0.2, 17.4))
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.11, bottomRadius = 0.12, height = 4, radialSegments = 20}))
    for _, side in ipairs({-1, 1}) do
        self.world:add({mesh = beam, materials = {dark}, transform = m.compose({side * 1.45, 0.71, 4.5})})
        for step = 0, 6 do
            self.world:add({mesh = post, materials = {dark}, transform = m.compose({side * 1.72, -0.75, 12.4 - step * 2.7})})
        end
    end

    local mirror = graphics3d.newMaterial({baseColor = {r = 0.95, g = 0.95, b = 0.95, a = 1}, metallic = 1, roughness = 0.02})
    local chalk = graphics3d.newMaterial({baseColor = {r = 0.8, g = 0.8, b = 0.8, a = 1}, roughness = 1})
    local stand = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.07, bottomRadius = 0.16, height = 0.85, radialSegments = 28}))
    local ball = shapes.sphere(0.45)
    for side, material in pairs({[-1] = mirror, [1] = chalk}) do
        self.world:add({mesh = stand, materials = {dark}, transform = m.compose({side * 1.3, 0.9 + 0.425, 5})})
        self.world:add({mesh = ball, materials = {material}, transform = m.compose({side * 1.3, 0.9 + 0.85 + 0.44, 5})})
    end
end

-- The calls that make the sky as the controls set it.
function Atmosphere:source()
    local clock = self.clock
    local keys = {}
    if self.air == 'hazy' then
        keys[#keys + 1] = 'hazeDensity = 6'
    elseif self.air == 'dusty' then
        keys[#keys + 1] = "airScattering = dust, hazeDensity = 6, ozoneDensity = 0, groundColor = '#8C5A3C', planetRadius = 3390000"
    end
    if self.altitude > 0 then
        keys[#keys + 1] = string.format('seaLevel = %d', -1000 * self.altitude)
    end
    if not self.dims then
        keys[#keys + 1] = 'dimsLights = false'
    end
    if self.alwaysFull then
        keys[#keys + 1] = 'moonPhases = false'
    end
    local air = #keys > 0 and string.format(', atmosphere = {%s}', table.concat(keys, ', ')) or ''
    local stars = self.sky.starIntensity == 0 and ', starIntensity = 0' or ''
    local lines = {
        string.format("local environment = lighting3d.newEnvironment({sky = 'atmosphere'%s%s})", stars, air),
        "graphics3d.setEnvironment(sky:addComponent('environment3d'), environment)",
        "sun:addComponent('light3d', {skyBody = 'sun', intensity = 10, castsShadows = not night})",
        "moon:addComponent('light3d', {skyBody = 'moon', intensity = 0.04, castsShadows = night})",
        string.format("sky:addComponent('timeOfDay3d', {hour = %.1f, day = %d, latitude = math.rad(%.0f), moonAge = %.1f, dayLength = %d})", clock:get('hour'), clock:get('day'), math.deg(clock:get('latitude')), clock:get('moonAge'), clock:get('dayLength')),
    }

    local layers = {}
    for index, layer in ipairs(self.sky.clouds or {}) do
        local body = layer.thickness > 0 and string.format('thickness = %d, erosion = %.2f, ', layer.thickness, layer.erosion) or ''
        layers[index] = string.format('{coverage = %.2f, density = %g, height = %d, %ssize = %d, wind = m.vec2(%g, %g)}', layer.coverage, layer.density, layer.height, body, layer.size, layer.wind.x, layer.wind.y)
    end
    if #layers > 0 then
        table.insert(lines, 2, string.format('environment.clouds = {%s}', table.concat(layers, ', ')))
    end
    return table.concat(lines, '\n')
end

function Atmosphere:update(dt)
    Atmosphere.super.update(self, dt)
    local hour = self.clock:get('hour')
    if self.clock:get('dayLength') > 0 then
        self:set('hour', {value = hour})
        self:set('moonAge', {value = self.clock:get('moonAge')})
        self:setCode(self:source())
    end
    local place = self.altitude > 0 and string.format('%d km over the sea level', self.altitude) or 'at the sea level'
    local minutes = math.floor(hour * 60) % 1440
    -- A view holds the shadow map of one light of the sky, so the sun casts shadows by day and the moon by night.
    local night = Atmosphere.heightOf(self.sun) < 0
    if night ~= self.night then
        self.night = night
        self.sunLight:set('castsShadows', not night)
        self.moonLight:set('castsShadows', night)
    end
    self:status(string.format('%02d:%02d, sun at %.0f degrees, moon at %.0f degrees, bay %s', minutes // 60, minutes % 60, Atmosphere.heightOf(self.sun), Atmosphere.heightOf(self.moon), place))
end

function Atmosphere:render()
    outdoors.render(self, self.world, self.eye)
end

function Atmosphere:exit()
    graphics3d.setQualityAsync({clouds = self.deviceClouds})
    Atmosphere.super.exit(self)
end

return Atmosphere
