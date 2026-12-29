-- Effects of the lens that an app offers: a warm glow over white, a wide glow, flares and shafts of the sun, each offered to every camera under a name of the app with "graphics3d.addPostEffect", and chained in different orders by two cameras side by side. The person drags the low sun, picks the chain of each camera, where a glow after the flares spreads the glow of their ghosts too, tunes the warm glow and the flares that every camera shares, pauses the warm glow through its connection and withdraws the flares and offers them again. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local LowSun = require('categories.graphics-3d.low-sun')
local RenderGallery = require('categories.plugins.render-gallery')
local RenderOffers = require('categories.plugins.render-offers')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local LensEffects = haylen.class('LensEffects', Stage3D)

LensEffects.panes = 2
LensEffects.yaw = math.rad(-10)
LensEffects.pitch = math.rad(14)

-- The chains of effects that a camera may name, in their order, by the id of the stepper.
LensEffects.chains = {
    none = {},
    warm = {'warmGlow'},
    wide = {'wideGlow'},
    glowFlares = {'warmGlow', 'sunFlares'},
    flaresGlow = {'sunFlares', 'warmGlow'},
    shafts = {'sunShafts', 'wideGlow'},
}
LensEffects.chainItems = {{id = 'none', text = 'No effects'}, {id = 'warm', text = 'Warm glow'}, {id = 'wide', text = 'Wide glow'}, {id = 'glowFlares', text = 'Warm glow, then flares'}, {id = 'flaresGlow', text = 'Flares, then warm glow'}, {id = 'shafts', text = 'Shafts, then wide glow'}}

-- The middle of the scene that the sun shines on.
LensEffects.center = m.vec3(0, 1, 0)

function LensEffects:enter()
    self:look({bounds = RenderGallery.bounds})
    self:ground(RenderGallery.plinth)
    self.turnAngle = 0
    self.warm = graphics3d.newBloom({intensity = 0.08, threshold = 1})
    self.flares = graphics3d.newLensFlares({intensity = 1})
    self.offers = RenderOffers(graphics3d.addPostEffect, self, {
        {name = 'warmGlow', value = self.warm},
        {name = 'wideGlow', value = graphics3d.newBloom({intensity = 0.05, levels = 8, radius = 2})},
        {name = 'sunFlares', value = self.flares},
        {name = 'sunShafts', value = graphics3d.newLightShafts({intensity = 0.8})},
    })
    self.picks = {'warm', 'flaresGlow'}
    self.galleries = {}
    self.suns = {}
    for index = 1, 2 do
        local pane = self.orbit.panes[index]
        self.galleries[index] = RenderGallery(self, index)
        pane.sun.color = {r = 1, g = 0.86, b = 0.66, a = 1}
        pane.sun.lensFlare = true
        pane.sun.lightShafts = true
        self.suns[index] = LowSun(pane.sun, LensEffects.center, m.vec3(-0.3, -0.1, 0.94))
        self:eye(index).antialiasing = 'temporal'
    end
    self:applyChains()
    self.ballPoint = m.vec3(-1.2, RenderGallery.ballRadius, 0.6)

    self:addHandle({id = 'sun', text = 'Sun', pane = 2, plane = 'sky', center = LensEffects.center, color = Test.warm, get = function() return self.suns[2]:getPoint() end, set = function(point) self:moveSun(point) end})
    self:addHandle({id = 'ball', text = 'Ball', pane = 2, box = RenderGallery.ballBox, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        act = 'Put the sun where you point',
        hint = 'Each camera runs its chain in order on its light. A warm glow after the flares spreads the glow of their ghosts too, and before them it glows only around the lamps and the sun. Both cameras share the offered effects by name, so tuning the warm glow or the flares changes every camera that names them. A paused effect stays offered and every camera skips it, and a withdrawn effect leaves the chains of the cameras.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Left camera', ui.stepper{id = 'left', items = LensEffects.chainItems, selected = self.picks[1], loop = true, onChange = function(event) self:pick(1, event.selected) end}},
            ui.formField{label = 'Right camera', ui.stepper{id = 'right', items = LensEffects.chainItems, selected = self.picks[2], loop = true, onChange = function(event) self:pick(2, event.selected) end}},
            ui.formField{label = 'Warm glow intensity', ui.slider{id = 'intensity', min = 0, max = 0.3, step = 0.01, value = self.warm.intensity, showValue = true, decimals = 2, onChange = function(event) self.warm.intensity = event.value end}},
            ui.formField{label = 'Warm glow threshold', ui.slider{id = 'threshold', min = 0, max = 4, step = 0.1, value = self.warm.threshold, showValue = true, decimals = 1, onChange = function(event) self.warm.threshold = event.value end}},
            ui.formField{label = 'Flares intensity', ui.slider{id = 'flares', min = 0, max = 3, step = 0.1, value = self.flares.intensity, showValue = true, decimals = 1, onChange = function(event) self.flares.intensity = event.value end}},
            ui.toggle{id = 'paused', text = 'Pause the warm glow', checked = false, onChange = function(event) self.offers:setPaused('warmGlow', event.checked) end},
            ui.toggle{id = 'offered', text = 'Offer the flares', checked = true, onChange = function(event) self:setFlaresOffered(event.checked) end},
        },
    })
end

function LensEffects:moveSun(point)
    for _, sun in ipairs(self.suns) do
        sun:move(point)
    end
end

function LensEffects:pick(pane, id)
    self.picks[pane] = id
    self:applyChains()
end

-- Each camera names the effects of its chain that are still offered, in the order of the chain.
function LensEffects:applyChains()
    for index, id in ipairs(self.picks) do
        Stage3D.changePost(self:eye(index), {effects = self.offers:keepOffered(LensEffects.chains[id])})
    end
end

-- Withdrawing the flares takes them out of the chains of the cameras first, and offering them again puts them back where a chain names them.
function LensEffects:setFlaresOffered(offered)
    if offered then
        self.offers:offer('sunFlares')
    else
        self.offers:withdraw('sunFlares')
    end
    self:applyChains()
end

-- A tap or the action button puts the sun where the ray points, a little above the horizon at least.
function LensEffects:act(ray)
    for _, sun in ipairs(self.suns) do
        sun:aim(ray)
    end
end

-- The calls with the effects, their connections and the chains of the cameras on screen.
function LensEffects:source()
    local paused = self.offers:isPaused('warmGlow')
    local offered = self.offers:isOffered('sunFlares')
    local lines = {
        string.format('local warm = graphics3d.newBloom({intensity = %.2f, threshold = %.1f})', self.warm.intensity, self.warm.threshold),
        string.format("%sgraphics3d.addPostEffect('warmGlow', warm, {owner = self})", paused and 'local warmOffer = ' or ''),
        string.format("local flaresOffer = graphics3d.addPostEffect('sunFlares', graphics3d.newLensFlares({intensity = %.1f}), {owner = self})", self.flares.intensity),
        'left.post = {effects = ' .. RenderGallery.listCode(self:eye(1).post.effects) .. '}',
        'right.post = {effects = ' .. RenderGallery.listCode(self:eye(2).post.effects) .. '}',
    }
    if paused then
        lines[#lines + 1] = 'warmOffer.blocked = true'
    end
    if not offered then
        lines[#lines + 1] = 'flaresOffer:disconnect()'
    end
    return table.concat(lines, '\n')
end

function LensEffects:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function LensEffects:update(dt)
    LensEffects.super.update(self, dt)
    self.turnAngle = self.turnAngle + dt * 0.4
    for _, gallery in ipairs(self.galleries) do
        gallery:turn(self.turnAngle)
        gallery:placeBall(self.ballPoint)
    end
    self:showCode()
    self:showTitles()
    local rendering = debugging.stats().rendering
    self:status(string.format('Sun %d degrees high. Warm glow %s, flares %s, %s on this device. Left runs %d, right runs %d, effects %d.', self.suns[2]:getElevation(), self.offers:describe('warmGlow'), self.offers:describe('sunFlares'), self.flares:support().state, #self:eye(1).post.effects, #self:eye(2).post.effects, rendering.effects3D or 0))
end

-- The title of each pane names what its camera draws with.
function LensEffects:showTitles()
    local texts = {}
    for index, id in ipairs(self.picks) do
        texts[index] = string.format('%s camera: %s', index == 1 and 'Left' or 'Right', LensEffects.textOf(id))
    end
    for index, text in ipairs(texts) do
        self:title(index, text)
    end
end

-- The text of a chain by its id.
function LensEffects.textOf(id)
    for _, item in ipairs(LensEffects.chainItems) do
        if item.id == id then
            return item.text
        end
    end
end

return LensEffects
