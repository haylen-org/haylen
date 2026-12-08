-- Distance falloff: a speaker on a stand plays music down a track marked every 5 meters in front of a listener, and its gain falls with its distance by the fade model of the world. The person drags the speaker along the track and picks the model, the reference distance, the maximum distance and the rolloff, while a chart beside the scene draws the gain by distance from `audio.distanceGain` with the speaker on it. The checks read the gain of the mix through `audio.spatialMix`.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AudioStage3D = require('categories.audio-3d.audio-stage')
local Results = require('harness.results')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')
local sounds = require('categories.audio.sounds')

local Distance = haylen.class('Distance', AudioStage3D)

Distance.yaw = math.rad(-35)
Distance.pitch = math.rad(24)

Distance.models = {{id = 'linear', text = 'Linear'}, {id = 'inverse', text = 'Inverse'}, {id = 'exponential', text = 'Exponential'}}

-- The settings of the world while the test runs, the length of the track and the gap between its posts, and the distances that the chart spans, in meters.
Distance.settings = {space = 'world', model = 'inverse', minDistance = 1, maxDistance = 30, rolloff = 1}
Distance.trackLength = 40
Distance.postGap = 5
Distance.chartRange = 45

-- The points of the curve of the chart, and the largest gap between the gain of the mix and the gain that a check expects that still passes.
Distance.curveSteps = 90
Distance.gainTolerance = 0.001

-- The size of the chart on the screen and the room around its plot for its title and its labels.
Distance.chartWidth = 380
Distance.chartHeight = 250
Distance.chartPadding = {left = 56, right = 20, top = 44, bottom = 44}

function Distance:enter()
    self.saved = audio.spatialization('world')
    audio.setSpatialization(Distance.settings)
    self.origin = m.vec3(0, 0, 0)
    self.speakerAt = m.vec3(0, AudioStage3D.earHeight, -8)
    self.worst = {model = 0, curve = 0}
    self.reported = {}
    self.results = Results(self.entry.code)

    self:addGround(Distance.trackLength + 16, m.vec3(0, 0, -Distance.trackLength / 2))
    local world = self:renderWorld()
    local block = shapes.box(1)
    local post = parts.material('stone')
    self.posts = {}
    for distance = Distance.postGap, Distance.trackLength, Distance.postGap do
        local at = m.vec3(1.4, 0.3, -distance)
        world:add({mesh = block, materials = {post}, transform = m.compose(at, nil, {0.12, 0.6, 0.12})})
        self.posts[#self.posts + 1] = {distance = distance, top = at + m.vec3(0, 0.4, 0)}
    end
    world:add({mesh = block, materials = {parts.material('stone', {roughness = 0.95})}, transform = m.compose({0, 0.01, -Distance.trackLength / 2}, nil, {1.6, 0.02, Distance.trackLength})})
    self.stand = world:add({mesh = parts.cylinder(), materials = {parts.material('ink')}})
    self.speaker = self:addSpeaker(0.5)
    self.listener = self:placeFigure(self:addFigure(), self.origin, m.vec3(0, 0, -1))
    audio.setListener(self.listener)
    self.voice = self:play(sounds.track('audio/music/calm-loop.mp3'), {loop = true, position = self.speakerAt})
    self:placeSpeakerOnStand()
    self.orbit:frame(m.box({-3, 0, -24}, {3, 2, 1}))

    self:addHandle({id = 'speaker', text = 'Speaker', color = Test.warm, box = m.box({-3, self.speakerAt.y, -Distance.trackLength}, {3, self.speakerAt.y, -0.3}), get = function() return self.speakerAt end, set = function(point) self:moveSpeaker(point) end})
    local settings = audio.spatialization('world')
    self:frame({
        hint = 'The speaker plays at full gain within the reference distance and fades past it by the model: linear falls to silence at the maximum distance with a rolloff of 1, inverse falls like sound in air and exponential falls faster or slower by the rolloff. Every model keeps the gain it reaches at the maximum distance beyond it.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Fade model', ui.segmentedControl{id = 'model', items = Distance.models, selected = settings.model, onChange = function(event) self:apply({model = event.value}) end}},
            ui.formField{label = 'Reference distance, in meters', ui.slider{id = 'minDistance', min = 0.5, max = 5, step = 0.5, value = settings.minDistance, showValue = true, decimals = 1, onChange = function(event) self:apply({minDistance = event.value}) end}},
            ui.formField{label = 'Maximum distance, in meters', ui.slider{id = 'maxDistance', min = 6, max = 60, step = 1, value = settings.maxDistance, showValue = true, decimals = 0, onChange = function(event) self:apply({maxDistance = event.value}) end}},
            ui.formField{label = 'Rolloff', ui.slider{id = 'rolloff', min = 0.1, max = 4, step = 0.1, value = settings.rolloff, showValue = true, decimals = 1, onChange = function(event) self:apply({rolloff = event.value}) end}},
        },
    })
end

function Distance:exit()
    Distance.super.exit(self)
    audio.setSpatialization(self.saved)
end

-- Changes the settings of the world that `changes` names and keeps the others.
function Distance:apply(changes)
    local settings = audio.spatialization('world')
    for key, value in pairs(changes) do
        settings[key] = value
    end
    audio.setSpatialization(settings)
end

function Distance:moveSpeaker(point)
    self.speakerAt = m.vec3(point.x, AudioStage3D.earHeight, point.z)
    self:placeSpeakerOnStand()
end

-- The speaker stands on its pole at the height of the ears and faces the listener.
function Distance:placeSpeakerOnStand()
    local at = self.speakerAt
    local toward = m.vec3(self.origin.x - at.x, 0, self.origin.z - at.z)
    self:placeSpeaker(self.speaker, at, toward:length() > 0.01 and toward or m.vec3(0, 0, 1))
    self.stand.transform = m.compose({at.x, 0.7, at.z}, nil, {0.06, 1.4, 0.06})
end

-- The gain of a fade model at a distance, written out in Lua from the formulas of the guide.
function Distance.modelGain(settings, distance)
    local clamped = m.clamp(distance, settings.minDistance, settings.maxDistance)
    if settings.model == 'linear' then
        return m.clamp(1 - settings.rolloff * (clamped - settings.minDistance) / (settings.maxDistance - settings.minDistance), 0, 1)
    elseif settings.model == 'inverse' then
        return settings.minDistance / (settings.minDistance + settings.rolloff * (clamped - settings.minDistance))
    end
    return (clamped / settings.minDistance) ^ -settings.rolloff
end

function Distance:heardMix()
    return audio.spatialMix(self.voice)
end

function Distance:source()
    local settings = audio.spatialization('world')
    local at = self.speakerAt
    local lines = {
        string.format("audio.setSpatialization({space = 'world', model = '%s', minDistance = %.1f, maxDistance = %d, rolloff = %.1f})", settings.model, settings.minDistance, math.floor(settings.maxDistance + 0.5), settings.rolloff),
        'local speaker = audio.play(music, {loop = true, position = m.vec3(0, 1.6, -8)})',
        string.format('audio.setPosition(speaker, %.1f, 1.6, %.1f)', at.x, at.z),
        string.format("print(audio.distanceGain(%.1f, 'world')) -- %.3f", self:distance(), audio.distanceGain(self:distance(), 'world')),
    }
    return table.concat(lines, '\n')
end

function Distance:distance()
    return (self.speakerAt - self.listener.position):length()
end

-- Keeps the largest gap of a check over the test, and shows it again whenever it grows.
function Distance:record(key, gap, name, detail)
    if self.reported[key] and gap <= self.worst[key] then
        return
    end
    self.reported[key] = true
    self.worst[key] = math.max(self.worst[key], gap)
    self.results:set(key, self.worst[key] <= Distance.gainTolerance and 'pass' or 'fail', name, string.format(detail, self.worst[key]))
end

-- The mix of the last frame came from the distance of that frame, which `heardDistance` keeps, and from the settings that hold now, since a change of the settings places the voices again at once.
function Distance:check(mix)
    local distance = self.heardDistance
    if not mix or not distance then
        return
    end
    self:record('model', math.abs(mix.gain - Distance.modelGain(audio.spatialization('world'), distance)), 'The gain follows the formula of the model', 'The largest gap between the gain of the mix and the formula of the model at the distance of the speaker is %.5f.')
    self:record('curve', math.abs(mix.gain - audio.distanceGain(distance, 'world')), 'The voice sits on the curve of the chart', 'The largest gap between the gain of the mix and "audio.distanceGain" at the distance of the speaker is %.5f.')
end

function Distance:update(dt)
    Distance.super.update(self, dt)
    local mix = audio.spatialMix(self.voice)
    self:check(mix)

    audio.setPosition(self.voice, self.speakerAt.x, self.speakerAt.y, self.speakerAt.z)
    local distance = self:distance()
    self.heardDistance = distance

    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
    local settings = audio.spatialization('world')
    self:status(string.format('Distance %.1f m, gain %.3f, by the %s model from %.1f m to %d m with a rolloff of %.1f.', distance, mix and mix.gain or 0, settings.model, settings.minDistance, math.floor(settings.maxDistance + 0.5), settings.rolloff))
end

-- The points of the curve of the gain by distance inside the plot, worked out again only when the settings of the world change.
function Distance:curve(plot)
    local settings = audio.spatialization('world')
    local key = string.format('%s %g %g %g %g %g %g %g', settings.model, settings.minDistance, settings.maxDistance, settings.rolloff, plot.x, plot.y, plot.width, plot.height)
    if key == self.curveKey then
        return self.curveCache
    end
    local points = {}
    for step = 0, Distance.curveSteps do
        local distance = step / Distance.curveSteps * Distance.chartRange
        points[#points + 1] = plot.x + distance / Distance.chartRange * plot.width
        points[#points + 1] = plot.y + plot.height * (1 - audio.distanceGain(distance, 'world'))
    end
    self.curveKey, self.curveCache = key, points
    return points
end

-- The chart of the gain by distance in the lower right corner of the play area, with the reference and the maximum distance and the speaker on the curve.
function Distance:drawChart()
    local stage = self.stage
    local width = math.min(Distance.chartWidth, stage.width - 32)
    local height = Distance.chartHeight
    local x, y = stage.x + stage.width - 16 - width, stage.y + stage.height - 16 - height
    local padding = Distance.chartPadding
    local plot = {x = x + padding.left, y = y + padding.top, width = width - padding.left - padding.right, height = height - padding.top - padding.bottom}
    local settings = audio.spatialization('world')

    graphics2d.drawShape({x, y, width, height}, {radius = 16, color = '#E0141824', borderWidth = 2, borderColor = Test.line, layer = 40})
    Test.caption('Gain by distance', x + 18, y + 12, {size = 20, color = Test.ink, wrap = false, layer = 41})
    graphics2d.drawLine(plot.x, plot.y, plot.x, plot.y + plot.height, 2, Test.muted, {layer = 41})
    graphics2d.drawLine(plot.x, plot.y + plot.height, plot.x + plot.width, plot.y + plot.height, 2, Test.muted, {layer = 41})
    Test.caption('1', plot.x - 10, plot.y, {size = 16, color = Test.muted, anchor = {1, 0.5}, wrap = false, layer = 41})
    Test.caption('0', plot.x - 10, plot.y + plot.height, {size = 16, color = Test.muted, anchor = {1, 0.5}, wrap = false, layer = 41})
    for distance = 0, Distance.chartRange, 15 do
        local label = distance == Distance.chartRange and string.format('%d m', distance) or tostring(distance)
        Test.caption(label, plot.x + distance / Distance.chartRange * plot.width, plot.y + plot.height + 8, {size = 16, color = Test.muted, anchor = {0.5, 0}, wrap = false, layer = 41})
    end
    for _, mark in ipairs({{settings.minDistance, Test.green}, {settings.maxDistance, Test.red}}) do
        if mark[1] <= Distance.chartRange then
            local markX = plot.x + mark[1] / Distance.chartRange * plot.width
            graphics2d.drawLine(markX, plot.y, markX, plot.y + plot.height, 2, mark[2], {layer = 41})
        end
    end
    graphics2d.drawStroke(self:curve(plot), {width = 3, color = Test.accent, layer = 42})

    local mix = audio.spatialMix(self.voice)
    local distance = math.min(self:distance(), Distance.chartRange)
    local dotX = plot.x + distance / Distance.chartRange * plot.width
    local dotY = plot.y + plot.height * (1 - (mix and mix.gain or 0))
    graphics2d.drawCircle(dotX, dotY, 8, Test.warm, {layer = 43})
end

-- Each post of the track shows its distance from the listener next to it.
function Distance:drawPosts()
    for _, post in ipairs(self.posts) do
        local x, y, depth = self:eye():project(post.top)
        if depth > 0 then
            Test.caption(string.format('%d m', post.distance), x, y, {size = 16, color = Test.ink, anchor = {0.5, 1}, wrap = false, layer = 39})
        end
    end
end

function Distance:draw()
    Distance.super.draw(self)
    self:drawPosts()
    self:drawChart()
end

return Distance
