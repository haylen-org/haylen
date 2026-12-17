-- Tone mappings that an app offers: a curve of flat bands like a cartoon and the soft curve of the test project, shader sources that include the output library of 3D, each offered to every camera under a name of the app with "graphics3d.addToneMapping", seen side by side with a curve of the engine. The person picks the curve of each camera, sets the tone settings that the banded curve reads, how fast it rolls off, how many bands it steps into and how soft their edges are, sets the exposure of both cameras, and withdraws the banded curve and offers it again. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local RenderGallery = require('categories.plugins.render-gallery')
local RenderOffers = require('categories.plugins.render-offers')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local BandedTone = haylen.class('BandedTone', Stage3D)

BandedTone.panes = 2
BandedTone.yaw = math.rad(-20)
BandedTone.pitch = math.rad(22)

BandedTone.engineCurves = {{id = 'agx', text = 'AgX'}, {id = 'aces', text = 'ACES'}, {id = 'neutral', text = 'Neutral'}, {id = 'reinhard', text = 'Reinhard'}}
BandedTone.appCurves = {{id = 'bands', text = 'Bands'}, {id = 'softRoll', text = 'Soft roll-off'}}

-- The shader of each curve of the app, compiled from its source in "content/shaders/".
BandedTone.shaders = {bands = 'shaders/band-tone.shader', softRoll = 'shaders/soft-tone.shader'}

-- The middle of the scene that the sun shines on, the direction of the sun at the start and how far its handle stands from the middle, close enough that the handle shows above the scene in the view.
BandedTone.center = m.vec3(0, 1, 0)
BandedTone.sunDirection = m.vec3(-0.5, -0.7, -0.5)
BandedTone.sunReach = 4

function BandedTone:enter()
    self:look({bounds = RenderGallery.bounds})
    self:ground(RenderGallery.plinth)
    self.turnAngle = 0
    self.offers = RenderOffers(graphics3d.addToneMapping, self, {
        {name = 'bands', value = assets.shader(BandedTone.shaders.bands)},
        {name = 'softRoll', value = assets.shader(BandedTone.shaders.softRoll)},
    })
    self.rollOff = 1.2
    self.bandCount = 4
    self.softness = 0.2
    self.exposure = OrbitView.exposure
    self.picks = {'agx', 'bands'}
    self.galleries = {}
    for index = 1, 2 do
        local pane = self.orbit.panes[index]
        self.galleries[index] = RenderGallery(self, index)
        self:eye(index).antialiasing = 'temporal'
    end
    self:moveSun(BandedTone.center - BandedTone.sunDirection:normalized() * BandedTone.sunReach)
    self:applyCurves()
    self.ballPoint = m.vec3(-1.2, RenderGallery.ballRadius, 0.6)

    self:addHandle({id = 'sun', text = 'Sun', pane = 2, plane = 'sky', center = BandedTone.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:addHandle({id = 'ball', text = 'Ball', pane = 2, box = RenderGallery.ballBox, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        act = 'Roll the ball where you point',
        hint = 'The banded curve rolls the light off like the soft curve, then steps its brightness into flat bands, so the spheres and the floor shade like a cartoon while the lamps keep their color. More bands come closer to the smooth curve, and soft edges blend each band into the next. A camera may name only an offered curve, so the right camera takes the curve of the engine while the banded curve is withdrawn. A tone mapping is never paused, since a view needs one to show its light.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Left camera', ui.stepper{id = 'left', items = BandedTone.engineCurves, selected = self.picks[1], wrap = true, onChange = function(event) self:pick(1, event.value) end}},
            ui.formField{label = 'Right camera', ui.stepper{id = 'right', items = BandedTone.appCurves, selected = self.picks[2], wrap = true, onChange = function(event) self:pick(2, event.value) end}},
            ui.formField{label = 'Roll-off', ui.slider{id = 'rollOff', min = 0.3, max = 3, step = 0.1, value = self.rollOff, showValue = true, decimals = 1, onChange = function(event) self:setTone('rollOff', event.value) end}},
            ui.formField{label = 'Bands', ui.slider{id = 'bands', min = 2, max = 8, step = 1, value = self.bandCount, showValue = true, decimals = 0, onChange = function(event) self:setTone('bandCount', event.value) end}},
            ui.formField{label = 'Edge softness', ui.slider{id = 'softness', min = 0.05, max = 1, step = 0.05, value = self.softness, showValue = true, decimals = 2, onChange = function(event) self:setTone('softness', event.value) end}},
            ui.formField{label = 'Exposure', ui.slider{id = 'exposure', min = 0.1, max = 1.5, step = 0.05, value = self.exposure, showValue = true, decimals = 2, onChange = function(event) self:setTone('exposure', event.value) end}},
            ui.toggle{id = 'offered', text = 'Offer the banded curve', checked = true, onChange = function(event) self:setBandsOffered(event.checked) end},
        },
    })
end

-- The sun of both cameras shines from the point of its handle toward the middle of the scene.
function BandedTone:moveSun(point)
    self.sunPoint = point
    local direction = (BandedTone.center - point):normalized()
    for _, pane in ipairs(self.orbit.panes) do
        pane.sun.direction = direction
    end
end

-- Sets one of the tone settings or the exposure, which both cameras take.
function BandedTone:setTone(key, value)
    self[key] = value
    self:applyCurves()
end

function BandedTone:pick(pane, name)
    self.picks[pane] = name
    self:applyCurves()
end

-- The right camera names its curve of the app while it is offered, and the curve of the left camera while it is not. Both cameras read the same tone settings, which only the curves of the app use.
function BandedTone:applyCurves()
    local right = self.offers:keepOffered({self.picks[2]})[1] or self.picks[1]
    local names = {self.picks[1], right}
    for index, name in ipairs(names) do
        local eye = self:eye(index)
        eye.toneMapping = name
        eye.toneSettings = m.vec4(self.rollOff, self.bandCount, self.softness, 0)
        eye.exposure = self.exposure
    end
end

-- The right camera takes the curve of the left camera once the banded curve is withdrawn, before it draws again.
function BandedTone:setBandsOffered(offered)
    if offered then
        self.offers:offer('bands')
    else
        self.offers:withdraw('bands')
    end
    self:applyCurves()
end

-- A tap or the action button rolls the ball to the point of the floor under it.
function BandedTone:act(ray)
    self.ballPoint = RenderGallery.ballPoint(ray) or self.ballPoint
end

-- The calls with the curves of the app, the curves of the cameras and the tone settings on screen.
function BandedTone:source()
    local offered = self.offers:isOffered('bands')
    local lines = {
        string.format("local bandsOffer = graphics3d.addToneMapping('bands', assets.shader('%s'), {owner = self})", BandedTone.shaders.bands),
        string.format("graphics3d.addToneMapping('softRoll', assets.shader('%s'), {owner = self})", BandedTone.shaders.softRoll),
        string.format("left.toneMapping = '%s'", self:eye(1).toneMapping),
        string.format("right.toneMapping = '%s'", self:eye(2).toneMapping),
        string.format('right.toneSettings = m.vec4(%.1f, %d, %.2f, 0)', self.rollOff, self.bandCount, self.softness),
        string.format('for _, camera in ipairs({left, right}) do camera.exposure = %.2f end', self.exposure),
    }
    if not offered then
        lines[#lines + 1] = 'bandsOffer:disconnect()'
    end
    return table.concat(lines, '\n')
end

function BandedTone:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function BandedTone:update(dt)
    BandedTone.super.update(self, dt)
    self.turnAngle = self.turnAngle + dt * 0.4
    for _, gallery in ipairs(self.galleries) do
        gallery:turn(self.turnAngle)
        gallery:placeBall(self.ballPoint)
    end
    self:showCode()
    self:showTitles()
    self:status(string.format('Left %s, right %s. Banded curve %s, %d bands with edges of %.2f after a roll-off of %.1f, exposure %.2f.', self:eye(1).toneMapping, self:eye(2).toneMapping, self.offers:describe('bands'), self.bandCount, self.softness, self.rollOff, self.exposure))
end

-- The title of each pane names what its camera draws with.
function BandedTone:showTitles()
    self:title(1, string.format('Left camera: %s', BandedTone.textOf(self:eye(1).toneMapping)))
    self:title(2, string.format('Right camera: %s', BandedTone.textOf(self:eye(2).toneMapping)))
end

-- The text of a curve by its name.
function BandedTone.textOf(name)
    for _, list in ipairs({BandedTone.engineCurves, BandedTone.appCurves}) do
        for _, item in ipairs(list) do
            if item.id == name then
                return item.text
            end
        end
    end
end

return BandedTone
