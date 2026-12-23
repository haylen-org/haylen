-- The hall: a long room of plaster and oak without a door, lit by a row of frosted windows in front of the pieces and by a skylight over them, whose beams draw stripes of sun on the floor. Every piece has a wall of its own color behind it and a brass ring in the floor where a person stands to look at it. Lengths are in meters, the hall runs along x, and the pieces stand toward negative z.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Collection = require('collection')
local Style = require('style')

local Hall = haylen.class('Hall')

Hall.size = m.vec3(15, 4, 8)
Hall.thickness = 0.3

-- The layer of the hall alone, which the capture of its reflections sees without the pieces.
Hall.layer = 2

-- The skylight along the whole hall: where its two edges lie along z, and how far apart its beams stand along x.
Hall.skylight = {back = -1.7, front = 1.3, beam = 1.7}

-- The windows of the front wall, between the piers that hold the roof.
Hall.windows = {count = 5, width = 2.2, bottom = 0.7, top = 3.3}

-- The light of the frosted glass, which the exposure of the views shows as a soft white, the sun that falls through the skylight from the side of the windows and the light that the plaster hands on.
Hall.glow = 2.4
Hall.sun = {color = '#FFFFF3E2', intensity = 4.7, direction = m.vec3(0.35, -0.8, -0.5)}
Hall.bounce = {sky = '#FFE9EBEE', ground = '#FFD8C7AE', intensity = 2.8}

-- The rings in the floor, which lie a few millimeters over the oak.
Hall.ring = {inner = 0.34, outer = 0.37, lift = 0.004, z = 0.35}

function Hall:init(world)
    self.world = world
    self.instances = {}
    self.materials = {
        plaster = graphics3d.newMaterial({baseColor = m.color(Style.color.plaster), roughness = 0.95}),
        oak = graphics3d.newMaterial({baseColor = m.color(Style.color.oak), roughness = 0.6}),
        beam = graphics3d.newMaterial({baseColor = m.color('#FF8C6F50'), roughness = 0.7}),
        brass = graphics3d.newMaterial({baseColor = m.color(Style.color.brass), roughness = 0.35, metallic = 1}),
        glass = graphics3d.newMaterial({baseColor = m.color(0, 0, 0), emissiveColor = m.color('#FFFFFAF0'), emissiveStrength = Hall.glow, roughness = 1}),
    }
    self:addFloor()
    self:addWalls()
    self:addWindows()
    self:addSkylight()
    self:addStations()
    world:addLight({type = 'directional', color = m.color(Hall.sun.color), intensity = Hall.sun.intensity, direction = Hall.sun.direction, castsShadows = true, shadowCascades = 2, shadowDistance = 18, sourceAngle = 0.03})
    world:addLight({type = 'hemisphere', color = m.color(Hall.bounce.sky), groundColor = m.color(Hall.bounce.ground), intensity = Hall.bounce.intensity})
end

-- Adds a box of the size around its middle. The rays of the controllers and of the pointer stop at every box of the hall, so nobody points through a wall.
function Hall:addBox(size, middle, material, castsShadows)
    local mesh = graphics3d.newMesh(graphics3d.primitives.box({size = size}), {pickable = true})
    local instance = self.world:add({mesh = mesh, materials = {material}, transform = m.compose(middle), layers = Hall.layer, castsShadows = castsShadows ~= false})
    self.instances[#self.instances + 1] = instance
    return instance
end

function Hall:addFloor()
    local size, thick = Hall.size, Hall.thickness
    self.floor = self:addBox(m.vec3(size.x + thick * 2, thick, size.z + thick * 2), m.vec3(0, -thick / 2, 0), self.materials.oak)
end

-- The wall behind the pieces and the two walls at the ends, each with a skirting of oak along its foot.
function Hall:addWalls()
    local size, thick = Hall.size, Hall.thickness
    local plaster, beam = self.materials.plaster, self.materials.beam
    self:addBox(m.vec3(size.x + thick * 2, size.y, thick), m.vec3(0, size.y / 2, -(size.z + thick) / 2), plaster)
    self:addBox(m.vec3(size.x, 0.12, 0.03), m.vec3(0, 0.06, -size.z / 2 + 0.015), beam)
    for _, side in ipairs({-1, 1}) do
        self:addBox(m.vec3(thick, size.y, size.z), m.vec3(side * (size.x + thick) / 2, size.y / 2, 0), plaster)
        self:addBox(m.vec3(0.03, 0.12, size.z - 0.06), m.vec3(side * (size.x / 2 - 0.015), 0.06, 0), beam)
    end
end

-- The front wall: a sill, a lintel, the piers between the windows and a pane of frosted glass in each window with a cross of beams before it.
function Hall:addWindows()
    local size, thick, windows = Hall.size, Hall.thickness, Hall.windows
    local plaster, beam = self.materials.plaster, self.materials.beam
    local z = (size.z + thick) / 2
    local height = windows.top - windows.bottom
    self:addBox(m.vec3(size.x + thick * 2, windows.bottom, thick), m.vec3(0, windows.bottom / 2, z), plaster)
    self:addBox(m.vec3(size.x + thick * 2, size.y - windows.top, thick), m.vec3(0, (size.y + windows.top) / 2, z), plaster)

    local pier = (size.x - windows.count * windows.width) / (windows.count + 1)
    local x = -size.x / 2
    for index = 1, windows.count + 1 do
        self:addBox(m.vec3(pier, height, thick), m.vec3(x + pier / 2, windows.bottom + height / 2, z), plaster)
        x = x + pier
        if index <= windows.count then
            local middle = m.vec3(x + windows.width / 2, windows.bottom + height / 2, z)
            self:addBox(m.vec3(windows.width, height, 0.04), middle, self.materials.glass, false)
            self:addBox(m.vec3(0.05, height, 0.06), middle - m.vec3(0, 0, 0.05), beam)
            self:addBox(m.vec3(windows.width, 0.05, 0.06), middle - m.vec3(0, 0, 0.052), beam)
            x = x + windows.width
        end
    end
end

-- The roof: plaster on both sides of a band of frosted glass, which lets the sun through, over beams that cross it.
function Hall:addSkylight()
    local size, thick, skylight = Hall.size, Hall.thickness, Hall.skylight
    local y = size.y + thick / 2
    local wide = size.x + thick * 2
    local back = -size.z / 2 - thick
    local front = size.z / 2 + thick
    self:addBox(m.vec3(wide, thick, skylight.back - back), m.vec3(0, y, (skylight.back + back) / 2), self.materials.plaster)
    self:addBox(m.vec3(wide, thick, front - skylight.front), m.vec3(0, y, (skylight.front + front) / 2), self.materials.plaster)

    local depth = skylight.front - skylight.back
    local middle = (skylight.front + skylight.back) / 2
    self:addBox(m.vec3(wide, 0.04, depth), m.vec3(0, size.y + thick - 0.02, middle), self.materials.glass, false)
    local spans = math.floor(size.x / skylight.beam)
    for index = 0, spans do
        local x = (index - spans / 2) * skylight.beam
        self:addBox(m.vec3(0.08, 0.2, depth), m.vec3(x, size.y + 0.1, middle), self.materials.beam)
    end
end

-- The colored wall behind each piece and the ring in the floor before it.
function Hall:addStations()
    local ring = Hall.ring
    local ringMesh = graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = ring.inner, outerRadius = ring.outer, thetaSegments = 64}))
    local panel = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(2.5, 2.9, 0.08), radius = 0.03}))
    for _, piece in ipairs(Collection.pieces) do
        local color = graphics3d.newMaterial({baseColor = m.color(piece.wall), roughness = 0.95})
        self:keep({mesh = panel, materials = {color}, transform = m.compose({piece.x, 1.75, -Hall.size.z / 2 + 0.03})})
        self:keep({mesh = ringMesh, materials = {self.materials.brass}, transform = m.compose({piece.x, ring.lift, ring.z}), castsShadows = false})
    end
end

function Hall:keep(options)
    options.layers = Hall.layer
    self.instances[#self.instances + 1] = self.world:add(options)
end

function Hall:setShown(shown)
    for _, instance in ipairs(self.instances) do
        instance.visible = shown
    end
end

return Hall
