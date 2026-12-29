-- Effects of the screen that an app offers: two occlusions, contact shadows and reflections of the floor, each offered to every camera under a name of the app with "graphics3d.addEffect", seen side by side by two cameras that name different lists of them. The person rolls a ball between the crates, picks the list of each camera, tunes the wide occlusion that both cameras share, pauses it through its connection, so every camera skips it while it still names it, and withdraws it and offers it again. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local RenderGallery = require('categories.plugins.render-gallery')
local RenderOffers = require('categories.plugins.render-offers')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local ScreenEffects = haylen.class('ScreenEffects', Stage3D)

ScreenEffects.panes = 2
ScreenEffects.yaw = math.rad(-20)
ScreenEffects.pitch = math.rad(24)

-- The lists of effects that a camera may name, by the id of the stepper.
ScreenEffects.lists = {
    none = {},
    wide = {'wideOcclusion'},
    tight = {'tightOcclusion'},
    wideContact = {'wideOcclusion', 'groundContact'},
    all = {'tightOcclusion', 'groundContact', 'floorMirror'},
}
ScreenEffects.listItems = {{id = 'none', text = 'No effects'}, {id = 'wide', text = 'Wide occlusion'}, {id = 'tight', text = 'Tight occlusion'}, {id = 'wideContact', text = 'Wide occlusion and contact'}, {id = 'all', text = 'Tight, contact and mirror'}}

function ScreenEffects:enter()
    self:look({bounds = RenderGallery.bounds})
    self:ground(RenderGallery.plinth)
    self.turnAngle = 0
    self.wide = graphics3d.newAmbientOcclusion({radius = 1.2, intensity = 1.2})
    self.offers = RenderOffers(graphics3d.addEffect, self, {
        {name = 'wideOcclusion', value = self.wide},
        {name = 'tightOcclusion', value = graphics3d.newAmbientOcclusion({radius = 0.3, intensity = 1.6})},
        {name = 'groundContact', value = graphics3d.newContactShadows({length = 0.4})},
        {name = 'floorMirror', value = graphics3d.newScreenReflections({distance = 8})},
    })
    self.picks = {'none', 'wideContact'}
    self.galleries = {RenderGallery(self, 1), RenderGallery(self, 2)}
    for index = 1, 2 do
        self:eye(index).antialiasing = 'temporal'
    end
    self:applyLists()
    self.ballPoint = m.vec3(-1.2, RenderGallery.ballRadius, 0.6)

    self:addHandle({id = 'ball', text = 'Ball', pane = 2, box = RenderGallery.ballBox, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        act = 'Roll the ball where you point',
        hint = 'The ball darkens the floor under it through the occlusions and the contact shadows. Both cameras share the offered effects by name, so tuning the wide occlusion changes every camera that names it. A paused effect stays offered and every camera skips it, and a withdrawn effect leaves the lists of the cameras, since a camera may name only an offered effect.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Left camera', ui.stepper{id = 'left', items = ScreenEffects.listItems, selected = self.picks[1], wrap = true, onChange = function(event) self:pick(1, event.selected) end}},
            ui.formField{label = 'Right camera', ui.stepper{id = 'right', items = ScreenEffects.listItems, selected = self.picks[2], wrap = true, onChange = function(event) self:pick(2, event.selected) end}},
            ui.formField{label = 'Wide occlusion radius in meters', ui.slider{id = 'radius', min = 0.2, max = 3, step = 0.1, value = self.wide.radius, showValue = true, decimals = 1, onChange = function(event) self.wide.radius = event.value end}},
            ui.formField{label = 'Wide occlusion intensity', ui.slider{id = 'intensity', min = 0, max = 3, step = 0.1, value = self.wide.intensity, showValue = true, decimals = 1, onChange = function(event) self.wide.intensity = event.value end}},
            ui.toggle{id = 'paused', text = 'Pause the wide occlusion', checked = false, onChange = function(event) self.offers:setPaused('wideOcclusion', event.checked) end},
            ui.toggle{id = 'offered', text = 'Offer the wide occlusion', checked = true, onChange = function(event) self:setOffered(event.checked) end},
        },
    })
end

function ScreenEffects:pick(pane, id)
    self.picks[pane] = id
    self:applyLists()
end

-- Each camera names the effects of its list that are still offered.
function ScreenEffects:applyLists()
    for index, id in ipairs(self.picks) do
        self:eye(index).effects = self.offers:keepOffered(ScreenEffects.lists[id])
    end
end

-- Withdrawing the wide occlusion takes it out of the lists of the cameras first, and offering it again puts it back where a list names it.
function ScreenEffects:setOffered(offered)
    if offered then
        self.offers:offer('wideOcclusion')
        self:set('paused', {checked = false})
    else
        self.offers:withdraw('wideOcclusion')
    end
    self:applyLists()
end

-- A tap or the action button rolls the ball to the point of the floor under it.
function ScreenEffects:act(ray)
    self.ballPoint = RenderGallery.ballPoint(ray) or self.ballPoint
end

-- The calls with the effect, its connection and the lists of the cameras on screen.
function ScreenEffects:source()
    local state
    if not self.offers:isOffered('wideOcclusion') then
        state = 'connection:disconnect()'
    else
        state = string.format('connection.blocked = %s', tostring(self.offers:isPaused('wideOcclusion')))
    end
    return table.concat({
        string.format('local wide = graphics3d.newAmbientOcclusion({radius = %.1f, intensity = %.1f})', self.wide.radius, self.wide.intensity),
        "local connection = graphics3d.addEffect('wideOcclusion', wide, {owner = self})",
        state,
        'left.effects = ' .. RenderGallery.listCode(self:eye(1).effects),
        'right.effects = ' .. RenderGallery.listCode(self:eye(2).effects),
        string.format("print(wide:support().state) -- '%s'", self.wide:support().state),
    }, '\n')
end

function ScreenEffects:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ScreenEffects:update(dt)
    ScreenEffects.super.update(self, dt)
    self.turnAngle = self.turnAngle + dt * 0.4
    for _, gallery in ipairs(self.galleries) do
        gallery:turn(self.turnAngle)
        gallery:placeBall(self.ballPoint)
    end
    self:showCode()
    self:showTitles()
    local rendering = debugging.stats().rendering
    self:status(string.format('Wide occlusion %s, %s on this device. Left names %d, right names %d, effects run %d.', self.offers:describe('wideOcclusion'), self.wide:support().state, #self:eye(1).effects, #self:eye(2).effects, rendering.effects3D or 0))
end

-- The title of each pane names what its camera draws with.
function ScreenEffects:showTitles()
    local texts = {}
    for index, id in ipairs(self.picks) do
        texts[index] = string.format('%s camera: %s', index == 1 and 'Left' or 'Right', ScreenEffects.textOf(id))
    end
    for index, text in ipairs(texts) do
        self:title(index, text)
    end
end

-- The text of a list of effects by its id.
function ScreenEffects.textOf(id)
    for _, item in ipairs(ScreenEffects.listItems) do
        if item.id == id then
            return item.text
        end
    end
end

return ScreenEffects
