-- Effect chains: a looping melody plays through a chain of effects that a table of descriptions makes, picked among a radio, a monster, a jet and an old console, with a sweep that tweens the named effect of each chain. The chain draws as a row of boxes with the value of each effect. The checks read the order of the effects of the voice through `voice.effects`, the names of the chain and whether each effect processes the voice.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local AudioTest = require('categories.audio.audio-test')
local Results = require('harness.results')
local Test = require('harness.test')
local sounds = require('categories.audio.sounds')

local EffectChains = haylen.class('EffectChains', AudioTest)

-- Each chain is plain data: the descriptions of its effects in order, and the named effect, the property and the range that its sweep moves.
EffectChains.chains = {
    {id = 'radio', text = 'Radio', sweep = {'squeeze', 'threshold', -36, -12}, effects = {
        {kind = 'highpass', cutoff = 500},
        {kind = 'lowpass', cutoff = 3000},
        {kind = 'compressor', name = 'squeeze', threshold = -28, ratio = 8, makeup = 6},
        {kind = 'distortion', drive = 10, wet = 0.35, dry = 0.65},
    }},
    {id = 'monster', text = 'Monster', sweep = {'pitch', 'semitones', -12, -3}, effects = {
        {kind = 'pitchShift', name = 'pitch', semitones = -7},
        {kind = 'distortion', drive = 6, wet = 0.3, dry = 0.7},
        {kind = 'reverb', roomSize = 0.7, wet = 0.25},
    }},
    {id = 'jet', text = 'Jet', sweep = {'sweep', 'rate', 0.05, 1}, effects = {
        {kind = 'flanger', name = 'sweep', rate = 0.2, feedback = 0.8, depth = 0.004},
        {kind = 'chorus', wet = 0.4},
        {kind = 'gain', volume = 0.8},
    }},
    {id = 'console', text = 'Old console', sweep = {'crush', 'bits', 3, 10}, effects = {
        {kind = 'bitcrusher', name = 'crush', bits = 6, downsample = 3},
        {kind = 'lowpass', cutoff = 6000},
        {kind = 'gain', name = 'side', pan = -0.3},
    }},
}

-- The value that each box of the chain shows under its kind.
EffectChains.shown = {highpass = 'cutoff', lowpass = 'cutoff', compressor = 'reduction', distortion = 'drive', pitchShift = 'semitones', reverb = 'roomSize', flanger = 'rate', chorus = 'rate', gain = 'volume', bitcrusher = 'bits'}

EffectChains.code = [[
local radio = audio.newEffects({
    {kind = 'highpass', cutoff = 500},
    {kind = 'compressor', name = 'squeeze', threshold = -28, ratio = 8},
    {kind = 'distortion', drive = 10, wet = 0.35, dry = 0.65},
})
audio.play(melody, {loop = true, effects = radio})
tween.to(radio.squeeze, 2, {threshold = -12})]]

function EffectChains:enter()
    self.chain = EffectChains.chains[1]
    self.sweeping = false
    self.results = Results(self.entry.code)
    self:build()
    self:frame({
        code = EffectChains.code,
        hint = 'Pick a chain, and sweep its named effect to hear the parameter move.',
        focus = 'chain',
        controls = {
            ui.formField{label = 'Chain', ui.segmentedControl{id = 'chain', items = sounds.items(EffectChains.chains), selected = self.chain.id, onChange = function(event) self:choose(event.value) end}},
            ui.toggle{id = 'sweep', text = 'Sweep the named effect', checked = self.sweeping, onChange = function(event) self:setSweep(event.checked) end},
            self.results:view('Checks', {whole = true}),
        },
    })
    self.results:show(self.gui)
end

function EffectChains:exit()
    EffectChains.super.exit(self)
    self.voice:stop({fadeOut = 0.2})
end

-- A new chain plays on a new voice, while the voice of the old chain fades out and lets its effects ring out.
function EffectChains:build()
    if self.voice then
        self.voice:stop({fadeOut = 0.2})
    end
    self.effects = audio.newEffects(self.chain.effects)
    self.voice = audio.play(sounds.get('audio/generated/pluck-loop.wav'), {loop = true, volume = 0.8, effects = self.effects})
    self:setSweep(self.sweeping)
end

function EffectChains:choose(id)
    self.chain = sounds.find(EffectChains.chains, id)
    self:build()
end

-- The sweep tweens the property of the named effect between the two ends of its range and back, until it stops or the chain changes.
function EffectChains:setSweep(value)
    self.sweeping = value
    if self.sweepTween then
        self.sweepTween:cancel()
        self.sweepTween = nil
    end
    if value then
        local name, property, low, high = table.unpack(self.chain.sweep)
        local target = self.effects[name]
        target[property] = low
        self.sweepTween = tween.to(target, 2, {[property] = high}, {repeatCount = -1, loopMode = 'pingPong', owner = self})
    end
end

function EffectChains:update(dt)
    EffectChains.super.update(self, dt)
    self:check()
    if AudioTest.locked() then
        self:status('The output waits for the first click, tap or key on the page, and the chain stays silent until then.')
    else
        local name, property = table.unpack(self.chain.sweep)
        self:status(string.format('The %s chain holds %d effects, and its effect "%s" has a %s of %.2f.', self.chain.text:lower(), #self.effects, name, property, self.effects[name][property]))
    end
end

-- The voice runs the effects of the chain in the order of the descriptions, each one processing it, and the named effects are the ones at their places.
function EffectChains:check()
    local list = self.voice.effects
    local ordered = #list == #self.chain.effects
    local attached = true
    for index, effect in ipairs(self.effects) do
        ordered = ordered and list[index] == effect
        attached = attached and effect.attached
    end
    self.results:set('order', ordered and attached and 'pass' or 'fail', 'The voice runs the chain in order', string.format('The voice runs %d effects in the order of the %d descriptions, and every one of them processes it.', #list, #self.chain.effects))

    local named = true
    for index, description in ipairs(self.chain.effects) do
        if description.name then
            named = named and self.effects[description.name] == self.effects[index]
        end
    end
    self.results:set('names', named and 'pass' or 'fail', 'The names reach their effects', 'Every description with a name puts its effect under that name of the chain.')
end

function EffectChains:draw(area)
    local count = #self.effects
    local left, top = 48, area.height * 0.3
    local gap = 24
    local width = (area.width - left * 2 - gap * (count - 1)) / count
    local height = math.min(160, area.height * 0.35)
    Test.caption('Melody', left, top - 48, {size = 24, color = Test.ink})
    for index, description in ipairs(self.chain.effects) do
        local effect = self.effects[index]
        local x = left + (index - 1) * (width + gap)
        local named = description.name == self.chain.sweep[1]
        graphics2d.drawShape({x, top, width, height}, {radius = 14, color = Test.surface, borderWidth = named and 3 or 1, borderColor = named and Test.accent or Test.line, layer = 1})
        Test.caption(description.kind, x + width / 2, top + 24, {size = 22, color = Test.ink, anchor = {0.5, 0}, layer = 2})
        local property = EffectChains.shown[description.kind]
        Test.caption(string.format('%s %.2f', property, effect[property]), x + width / 2, top + 64, {size = 19, color = Test.muted, anchor = {0.5, 0}, layer = 2})
        if description.name then
            Test.caption(string.format('"%s"', description.name), x + width / 2, top + height - 40, {size = 19, color = Test.accent, anchor = {0.5, 0}, layer = 2})
        end
        if index < count then
            graphics2d.drawLine(x + width + 4, top + height / 2, x + width + gap - 4, top + height / 2, 3, Test.line, {layer = 1})
        end
    end
    Test.caption('Output', area.width - left, top + height + 24, {size = 24, color = Test.ink, anchor = {1, 0}})
    AudioTest.lockNote(area.width - 48, 12)
end

return EffectChains
