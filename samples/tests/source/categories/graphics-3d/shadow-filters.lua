-- Shadow filters: a plank that leans from the plinth up over it and a ball on a pole, in four panes side by side under a spot light that filters its shadows with "pcf", "pcss", "vsm" and "evsm", each pane close on the shadow of the plank from where it leaves the plinth to where it falls far below it, with the size of the source of the light, the blur of the variance filters, how strongly they cut the light that leaks through and a sun that filters its shadows as the spot of its pane does.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local ShadowFilters = haylen.class('ShadowFilters', Stage3D)

ShadowFilters.panes = 4

ShadowFilters.filters = {'pcf', 'pcss', 'vsm', 'evsm'}
ShadowFilters.filterNames = {pcf = 'PCF', pcss = 'PCSS', vsm = 'VSM', evsm = 'EVSM'}
ShadowFilters.sources = {{id = '0.08', text = 'Small source'}, {id = '0.3', text = 'Medium source'}, {id = '0.6', text = 'Large source'}}
ShadowFilters.blurs = {{id = '0', text = 'No blur'}, {id = '2', text = '2 texels'}, {id = '4', text = '4 texels'}, {id = '8', text = '8 texels'}}
ShadowFilters.leaks = {{id = '0', text = 'No cut'}, {id = '1', text = 'Default cut'}, {id = '3', text = 'Strong cut'}}

-- Where the spot of each pane hangs and where it shines, from the right of the stand down toward the left, so every shadow falls on the open plinth beside what casts it, where the camera sees it.
ShadowFilters.spotAt = m.vec3(1.2, 3.2, 0.2)
ShadowFilters.spotDirection = m.vec3(-1.8, -3.2, -0.2)

-- Where the ball stands at the top of its pole, inside the cone of the spot.
ShadowFilters.ballAt = m.vec3(0.6, 0.9, -0.5)

-- The faint sky that leaves the spot to show its shadows.
ShadowFilters.skyIntensity = 0.6

-- The radius of the source of the spots, the blur of the variance filters and how strongly they cut the light that leaks through that the test starts with.
ShadowFilters.source = 0.3
ShadowFilters.blur = 4
ShadowFilters.leakReduction = 1

-- The shadows of the plank and of the ball on the plinth, from the sharp start of the shadow of the plank where it leaves the plinth at the front to its soft end below the high back of the plank, which each pane frames close.
ShadowFilters.bounds = m.box3d({-0.95, 0, -1.05}, {0.75, 0.3, 1.45})
ShadowFilters.yaw = math.rad(-10)
ShadowFilters.pitch = math.rad(52)

function ShadowFilters:enter()
    self:look({bounds = ShadowFilters.bounds, yaw = ShadowFilters.yaw, pitch = ShadowFilters.pitch})
    self:ground({size = m.vec2(5, 5.5), center = m.vec2(-0.2, 0.1)})
    local primitives = graphics3d.primitives
    local plank = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.5, 0.06, 2.2), radius = 0.025, segments = 3}))
    local ball = graphics3d.newMesh(primitives.sphere({radius = 0.2, widthSegments = 40, heightSegments = 20}))
    local top = ShadowFilters.ballAt
    local pole = graphics3d.newMesh(primitives.cylinder({topRadius = 0.025, bottomRadius = 0.025, height = ShadowFilters.ballAt.y, radialSegments = 16}))
    self.values = {source = ShadowFilters.source, blur = ShadowFilters.blur, leakReduction = ShadowFilters.leakReduction, sun = false}
    self.spots = {}
    self.suns = {}
    for index, filter in ipairs(ShadowFilters.filters) do
        local world = self:renderWorld(index)
        -- The plank touches the plinth at its front end, so its shadow starts sharp there and softens as it rises toward the back.
        world:add({mesh = plank, materials = {self:material('wood')}, transform = m.compose({0, 0.62, 0.2}, m.fromAxisAngle(m.right(), 0.6))})
        -- The ball stands high on a thin pole, so its shadow falls far from it and the soft filters blur it the most.
        world:add({mesh = pole, materials = {self:material('metal')}, transform = m.compose({top.x, top.y / 2, top.z})})
        world:add({mesh = ball, materials = {self:material('bad')}, transform = m.compose(top)})
        self.spots[index] = world:addLight({type = 'spot', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 60, range = 8, position = ShadowFilters.spotAt, direction = ShadowFilters.spotDirection, innerConeAngle = 0.3, outerConeAngle = 0.55, castsShadows = true, shadowFilter = filter, sourceRadius = ShadowFilters.source, shadowBlur = ShadowFilters.blur})
        local rig = self:rig(index)
        rig.sky.intensity = ShadowFilters.skyIntensity
        rig.sun.visible = false
        rig.sun.shadowFilter = filter
        rig.sun.shadowCascades = 2
        rig.sun.shadowDistance = 12
        rig.sun.sourceAngle = ShadowFilters.source * 0.5
        rig.sun.shadowBlur = ShadowFilters.blur
        self.suns[index] = rig.sun
        self:title(index, ShadowFilters.filterNames[filter])
    end
    self:showCode()
    self:frame({
        hint = 'Each pane shows the shadow of the same plank under a spot that filters it another way. PCF keeps one hard edge along the whole shadow. PCSS starts sharp where the plank leaves the plinth and softens as the plank rises, more with a larger source, and the ball high on its pole casts the softest shadow. VSM and EVSM blur the whole edge by the texels of the blur, and their cut takes the faint outer light of the edge away.',
        controls = {
            ui.formField{label = 'Source', ui.stepper{id = 'source', items = ShadowFilters.sources, selected = '0.3', loop = true, onChange = function(event) self:setSource(tonumber(event.selected)) end}},
            ui.formField{label = 'Blur', ui.stepper{id = 'blur', items = ShadowFilters.blurs, selected = '4', loop = true, onChange = function(event) self:setBlur(tonumber(event.selected)) end}},
            ui.formField{label = 'Leak cut', ui.stepper{id = 'leak', items = ShadowFilters.leaks, selected = '1', loop = true, onChange = function(event) self:setLeakReduction(tonumber(event.selected)) end}},
            ui.toggle{id = 'sun', text = 'Sun with the filter of its pane', checked = false, onChange = function(event) self:setSun(event.checked) end},
        },
    })
end

-- The radius of the source of the spots, and the angle of the suns, which grows with it.
function ShadowFilters:setSource(radius)
    self.values.source = radius
    for index, spot in ipairs(self.spots) do
        spot.sourceRadius = radius
        self.suns[index].sourceAngle = radius * 0.5
    end
    self:showCode()
end

function ShadowFilters:setBlur(texels)
    self.values.blur = texels
    for index, spot in ipairs(self.spots) do
        spot.shadowBlur = texels
        self.suns[index].shadowBlur = texels
    end
    self:showCode()
end

function ShadowFilters:setLeakReduction(value)
    self.values.leakReduction = value
    for index, spot in ipairs(self.spots) do
        spot.shadowLeakReduction = value
        self.suns[index].shadowLeakReduction = value
    end
    self:showCode()
end

function ShadowFilters:setSun(shown)
    self.values.sun = shown
    for _, sun in ipairs(self.suns) do
        sun.visible = shown
    end
    self:showCode()
end

-- The card shows a spot of each kind of filter with the values on screen, and the sun of a pane while it shines.
function ShadowFilters:showCode()
    local values = self.values
    local lines = {
        "local spot = {type = 'spot', intensity = 60, range = 8, position = m.vec3(1.2, 3.2, 0.2), castsShadows = true}",
        string.format("spot.shadowFilter, spot.sourceRadius = 'pcss', %g", values.source),
        'left:addLight(spot)',
        string.format("spot.shadowFilter, spot.shadowBlur, spot.shadowLeakReduction = 'vsm', %g, %g", values.blur, values.leakReduction),
        'right:addLight(spot)',
    }
    if values.sun then
        lines[#lines + 1] = string.format("left:addLight({type = 'directional', castsShadows = true, shadowFilter = 'pcss', sourceAngle = %g})", values.source * 0.5)
    end
    self:setCode(table.concat(lines, '\n'))
end

function ShadowFilters:update(dt)
    ShadowFilters.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Filters PCF, PCSS, VSM, EVSM, shadow tiles drawn %d, kept %d', rendering.shadowTiles3D or 0, rendering.shadowTilesCached3D or 0))
end

return ShadowFilters
