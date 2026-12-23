-- Videos: a television and a crank theater of one glTF file, whose screens show textures of KHR_texture_video that play the clip of the Video tests from its own file. The television plays by itself over and over, and the animation of the file turns the crank of the theater and moves the playhead of its video with it, so the picture of the theater runs, stops and goes back with the crank. The test plays nothing itself: it reads the videos of the copy with `graphics3d.modelVideos`, pauses the television, gives it its sound and moves the time of the animation.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Videos = haylen.class('Videos', Stage3D)

Videos.file = 'models-3d/screens.glb'

-- The camera starts on the side of the crank.
Videos.yaw = math.rad(22)

-- The seconds of the clip that the crank runs through in each second of its animation, how far the picture of the theater may be from the crank, and the seconds that the videos have to play.
Videos.pace = 0.5
Videos.tolerance = 0.25
Videos.patience = 15

Videos.names = {played = 'The television plays the video of its texture', cranked = 'The video of the theater follows its crank'}

Videos.code = [[
local root = assets.load('models-3d/screens.glb'):instantiate(tree)
local television, theater = table.unpack(graphics3d.modelVideos(root))
television.muted = false
local crank = animation3d.animator(root:component('animator3d'))
crank.clip = 'Crank' -- It moves the playhead of the theater.]]

function Videos:enter()
    self.results = Results(self.entry.code)
    self.results:set('played', 'waiting', Videos.names.played, 'The video opens.')
    self.results:set('cranked', 'waiting', Videos.names.cranked, 'The video opens.')
    self.clock, self.waiting = 0, {played = true, cranked = true}

    local root = assets.load(Videos.file):instantiate(nodes3d.tree(self:nodesWorld()))
    self.television, self.theater = table.unpack(graphics3d.modelVideos(root))
    self.crank = animation3d.animator(root:component('animator3d'))
    self.crank.clip = 'Crank'
    self.crankLength = self.crank.clips[1].duration
    self.televisionLabel = self:label({node = root:find('Screens/Television'), text = 'Television', box = m.box3d({-0.72, -0.88, -0.3}, {0.72, 0.96, 0.35})})
    self.theaterLabel = self:label({node = root:find('Screens/Theater'), text = 'Crank theater', box = m.box3d({-0.75, -0.88, -0.33}, {1.05, 0.6, 0.34})})

    self:look({bounds = m.box3d({-1.7, 0, -0.35}, {1.9, 1.85, 0.35})})
    self:ground()
    self:frame({
        hint = 'The model file brings both videos. The television plays by itself, and the theater shows the picture that its crank stands at, so turn the crank by hand to run its video ahead and back.',
        controls = {
            ui.toggle{id = 'playing', text = 'Television plays', checked = true, onChange = function(event) self:play(event.checked) end},
            ui.toggle{id = 'sound', text = 'Television sound', checked = false, onChange = function(event) self:hear(event.checked) end},
            ui.toggle{id = 'turning', text = 'Crank turns by itself', checked = true, onChange = function(event) self:release(event.checked) end},
            ui.formField{label = 'Turn the crank by hand', ui.slider{id = 'crank', min = 0, max = self.crankLength, step = 0.05, value = 0, onChange = function(event) self:turn(event.value) end}},
        },
    })
end

function Videos:play(on)
    if on then
        self.television:play()
    else
        self.television:pause()
    end
    self:showCode()
end

function Videos:hear(on)
    self.television.muted = not on
    self:showCode()
end

function Videos:release(on)
    self.crank.paused = not on
    self:showCode()
end

-- The hand on the crank stops its animation and picks its time.
function Videos:turn(time)
    self.crank.paused = true
    self.crank.time = time
    self:set('turning', {checked = false})
    self:showCode()
end

-- The card shows the calls behind what the screens show now.
function Videos:showCode()
    self:setCode(table.concat({
        string.format("local root = assets.load('%s'):instantiate(tree)", Videos.file),
        'local television, theater = table.unpack(graphics3d.modelVideos(root))',
        string.format('television.muted = %s', self.television.muted),
        self.television.playing and 'television:play()' or 'television:pause()',
        "local crank = animation3d.animator(root:component('animator3d'))",
        self.crank.paused and string.format('crank.paused, crank.time = true, %.2f', self.crank.time) or "crank.clip = 'Crank' -- It moves the playhead of the theater.",
    }, '\n'))
end

-- The seconds between the picture of the theater and the place of its crank, along the clip that starts again at its end.
function Videos:distance()
    local length = self.theater.duration
    if length == 0 then
        return 0
    end
    local apart = math.abs(self.theater.time - self.crank.time * Videos.pace) % length
    return math.min(apart, length - apart)
end

-- A video that the device does not play, or that shows no picture in time, fails its check with the reason.
function Videos:check(key, clip, close)
    if not self.waiting[key] then
        return
    end
    if clip.frameCount > 10 and not clip.seeking and close then
        self.waiting[key] = nil
        self.results:set(key, 'pass', Videos.names[key], string.format('It showed %d frames of %d by %d pixels and is at %.2f seconds.', clip.frameCount, clip.width, clip.height, clip.time))
    elseif clip.state == 'failed' or self.clock > Videos.patience then
        self.waiting[key] = nil
        self.results:set(key, 'fail', Videos.names[key], string.format('The video is %s with %d frames after %.1f seconds, at %.2f seconds of the clip.', clip.state, clip.frameCount, self.clock, clip.time))
    end
end

function Videos:hasPendingSteps()
    return next(self.waiting) ~= nil
end

function Videos:update(dt)
    Videos.super.update(self, dt)
    if not self.stage then
        return
    end
    self.clock = self.clock + dt
    self:check('played', self.television, true)
    self:check('cranked', self.theater, self:distance() < Videos.tolerance)
    if not self.crank.paused then
        self:set('crank', {value = self.crank.time})
    end
    Stage3D.setLabel(self.televisionLabel, string.format('Television\n%s at %.1f s', self.television.playing and 'Playing' or 'Paused', self.television.time))
    Stage3D.setLabel(self.theaterLabel, string.format('Crank theater\nPicture of %.1f s', self.theater.time))
    self:status(string.format('Television %.2f of %.2f seconds   Crank %.2f of %.2f seconds, theater %.2f of %.2f seconds', self.television.time, self.television.duration, self.crank.time, self.crankLength, self.theater.time, self.theater.duration))
end

return Videos
