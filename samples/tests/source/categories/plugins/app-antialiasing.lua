-- Antialiasing that an app offers: a calm temporal method, a crisp fast approximate method and a sharp morphological method, each offered to every camera under a name of the app with "graphics3d.addAntialiasing" and tuned while it runs, seen side by side by two cameras that name one each. The person picks the method of each camera, tunes the three methods, which every camera that names one follows, and pauses the method of the right camera through its connection, so its view shows the steps again. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local RenderGallery = require('categories.plugins.render-gallery')
local RenderOffers = require('categories.plugins.render-offers')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local AppAntialiasing = haylen.class('AppAntialiasing', Stage3D)

AppAntialiasing.panes = 2
AppAntialiasing.yaw = math.rad(-35)
AppAntialiasing.pitch = math.rad(20)

AppAntialiasing.methods = {{id = 'none', text = 'None'}, {id = 'calm', text = 'Calm temporal'}, {id = 'crisp', text = 'Crisp fast approximate'}, {id = 'sharp', text = 'Sharp morphological'}}

-- How each offered method is made, as the code card writes it.
AppAntialiasing.makers = {
    calm = 'graphics3d.newTemporalAntialiasing({feedback = %.2f})',
    crisp = 'graphics3d.newFxaa({subpixel = %.2f})',
    sharp = 'graphics3d.newSmaa({threshold = %.2f, cornerRounding = 0})',
}

function AppAntialiasing:enter()
    self:look({bounds = m.box3d({0.5, 0, -2.6}, {4.5, 2.2, 2.2})})
    self:ground(RenderGallery.plinth)
    self.turnAngle = 0
    self.methodsByName = {
        calm = graphics3d.newTemporalAntialiasing({feedback = 0.95}),
        crisp = graphics3d.newFxaa({subpixel = 0.25}),
        sharp = graphics3d.newSmaa({threshold = 0.1, cornerRounding = 0}),
    }
    self.offers = RenderOffers(graphics3d.addAntialiasing, self, {
        {name = 'calm', value = self.methodsByName.calm},
        {name = 'crisp', value = self.methodsByName.crisp},
        {name = 'sharp', value = self.methodsByName.sharp},
    })
    self.picks = {'crisp', 'calm'}
    self.galleries = {RenderGallery(self, 1), RenderGallery(self, 2)}
    for index, name in ipairs(self.picks) do
        local eye = self:eye(index)
        eye.samples = 1
        eye.antialiasing = name
    end
    self.ballPoint = m.vec3(0.4, RenderGallery.ballRadius, 0.8)

    local calm, crisp, sharp = self.methodsByName.calm, self.methodsByName.crisp, self.methodsByName.sharp
    self:addHandle({id = 'ball', text = 'Ball', pane = 2, box = RenderGallery.ballBox, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        act = 'Roll the ball where you point',
        hint = 'The turning frame, the posts and the wire show the steps of their edges. The calm method keeps more of each frame the higher its feedback and leaves a trail behind the rolling ball, the crisp method blends more of each pixel into its neighbors the higher its subpixel share, and the sharp method finds fewer edges the higher its threshold. A paused method stays offered, and the camera that names it draws without it.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Left camera', ui.stepper{id = 'left', items = AppAntialiasing.methods, selected = self.picks[1], loop = true, onChange = function(event) self:pick(1, event.selected) end}},
            ui.formField{label = 'Right camera', ui.stepper{id = 'right', items = AppAntialiasing.methods, selected = self.picks[2], loop = true, onChange = function(event) self:pick(2, event.selected) end}},
            ui.formField{label = 'Calm feedback', ui.slider{id = 'feedback', min = 0.5, max = 0.98, step = 0.01, value = calm.feedback, showValue = true, decimals = 2, onChange = function(event) calm.feedback = event.value end}},
            ui.formField{label = 'Crisp subpixel share', ui.slider{id = 'subpixel', min = 0, max = 1, step = 0.05, value = crisp.subpixel, showValue = true, decimals = 2, onChange = function(event) crisp.subpixel = event.value end}},
            ui.formField{label = 'Sharp threshold', ui.slider{id = 'threshold', min = 0.02, max = 0.4, step = 0.02, value = sharp.threshold, showValue = true, decimals = 2, onChange = function(event) sharp.threshold = event.value end}},
            ui.toggle{id = 'paused', text = 'Pause the method of the right camera', checked = false, onChange = function(event) self:pauseRight(event.checked) end},
        },
    })
end

-- A camera names one method, and a paused method of the right camera starts again when the camera picks another.
function AppAntialiasing:pick(pane, name)
    if pane == 2 and self.pausedName then
        self:pauseRight(false)
        self:set('paused', {checked = false})
    end
    self.picks[pane] = name
    self:eye(pane).antialiasing = self.methodsByName[name] and name or nil
end

-- Pauses or runs the offer of the method of the right camera, which every camera that names it follows. A camera without a method has nothing to pause.
function AppAntialiasing:pauseRight(paused)
    if self.pausedName then
        self.offers:setPaused(self.pausedName, false)
        self.pausedName = nil
    end
    local name = self.picks[2]
    if paused and self.methodsByName[name] then
        self.offers:setPaused(name, true)
        self.pausedName = name
    elseif paused then
        self:set('paused', {checked = false})
    end
end

-- A tap or the action button rolls the ball to the point of the floor under it.
function AppAntialiasing:act(ray)
    self.ballPoint = RenderGallery.ballPoint(ray) or self.ballPoint
end

-- The calls with the methods that the cameras name and their values on screen.
function AppAntialiasing:source()
    local lines = {}
    local written = {}
    for _, name in ipairs(self.picks) do
        local method = self.methodsByName[name]
        if method and not written[name] then
            written[name] = true
            local value = name == 'calm' and method.feedback or name == 'crisp' and method.subpixel or method.threshold
            lines[#lines + 1] = string.format('local %s = ' .. AppAntialiasing.makers[name], name, value)
            local keeps = name == self.pausedName and string.format('local %sOffer = ', name) or ''
            lines[#lines + 1] = string.format("%sgraphics3d.addAntialiasing('%s', %s, {owner = self})", keeps, name, name)
        end
    end
    for index, side in ipairs({'left', 'right'}) do
        local name = self.picks[index]
        lines[#lines + 1] = self.methodsByName[name] and string.format("%s.antialiasing = '%s'", side, name) or string.format('%s.antialiasing = nil', side)
    end
    if self.pausedName then
        lines[#lines + 1] = string.format('%sOffer.blocked = true', self.pausedName)
    end
    return table.concat(lines, '\n')
end

function AppAntialiasing:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function AppAntialiasing:update(dt)
    AppAntialiasing.super.update(self, dt)
    self.turnAngle = self.turnAngle + dt * 0.5
    for _, gallery in ipairs(self.galleries) do
        gallery:turn(self.turnAngle)
        gallery:placeBall(self.ballPoint)
    end
    self:showCode()
    self:showTitles()
    local right = self.picks[2]
    local method = self.methodsByName[right]
    local offer = method and string.format('%s, %s on this device', self.offers:describe(right), method:support().state) or 'built in'
    local methods = self.methodsByName
    local rendering = debugging.stats().rendering
    self:status(string.format('Right camera %s, %s. Calm feedback %.2f, crisp subpixel %.2f, sharp threshold %.2f. Passes %d.', right, offer, methods.calm.feedback, methods.crisp.subpixel, methods.sharp.threshold, rendering.passes or 0))
end

-- The title of each pane names what its camera draws with.
function AppAntialiasing:showTitles()
    local texts = {}
    for index, name in ipairs(self.picks) do
        local paused = name == self.pausedName and ', paused' or ''
        texts[index] = string.format('%s camera: %s%s', index == 1 and 'Left' or 'Right', AppAntialiasing.textOf(name), paused)
    end
    for index, text in ipairs(texts) do
        self:title(index, text)
    end
end

-- The text of a method by its name.
function AppAntialiasing.textOf(name)
    for _, item in ipairs(AppAntialiasing.methods) do
        if item.id == name then
            return item.text
        end
    end
end

return AppAntialiasing
