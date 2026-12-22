-- The native part of the plugin `native-demo` draws the island 30 times per second into buffers of the GPU of its platform, IOSurfaces on Apple platforms, hardware buffers on Android, shared textures of Direct3D 11 on Windows, DMA-BUFs on Linux and frames of the canvas on the web, and the graphics device samples each one as the texture of the stream without copying its pixels where its graphics API imports the buffer.
local haylen = require('haylen')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local FramesWithoutCopy = haylen.class('FramesWithoutCopy', DemoTest)

FramesWithoutCopy.code = [[
demo.startVideoAsync():await()
local stream = demo.videoStream()
ui.setImage('@frames', stream.texture)
stream:on('frame', function()
    local copies = stream.copiedFrameCount
    print(stream.frameCount - copies, copies)
end, {owner = self})]]

FramesWithoutCopy.image = '@frames-without-copy'
FramesWithoutCopy.framesToPass = 60
FramesWithoutCopy.directToPass = 30
FramesWithoutCopy.secondsToJudge = 4
FramesWithoutCopy.framesName = 'The frames of the GPU reach the texture'
FramesWithoutCopy.directName = 'The GPU samples the frames without a copy'

function FramesWithoutCopy:enter()
    self:frame{
        hint = 'The video starts when the test opens and shows one pixel of each frame for each unit of the UI.',
        checksEmpty = 'The checks show once the native part sends its frames.',
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 12,
                ui.label{text = 'Video at full resolution', font = 'heading'},
                ui.stack{grow = 1, align = 'center',
                    DemoTest.placeholder('waiting', 'plugins/video.svg', 'The frames that the native part draws on the GPU show here.'),
                    ui.image{id = 'frames', radius = 12, visible = false},
                },
                ui.label{id = 'readout', text = 'Frames 0, without a copy 0, copied 0', font = 'monospace'},
                ui.label{id = 'timing', text = 'Frame time -', color = 'textMuted'},
            },
        },
    }
    self:act(function() self:start() end)
end

function FramesWithoutCopy:start()
    local started, _, failure = demo.startVideoAsync():await()
    if failure then
        self.results:failure('frames', FramesWithoutCopy.framesName, failure)
        return
    end
    self.stream = demo.videoStream()
    self.started = haylen.elapsed()
    self.last = nil
    self.interval = 0
    self.stream:on('frame', function() self:received() end, {owner = self})
    ui.setImage(FramesWithoutCopy.image, self.stream.texture)
    self:set('frames', {image = FramesWithoutCopy.image, width = started.width, height = started.height, visible = true})
    self:set('waiting', {visible = false})
    local buffers = started.buffers and string.format(' Its buffers: %s.', started.buffers) or ''
    self.results:set('frames', 'waiting', FramesWithoutCopy.framesName, string.format('%s draws %d by %d frames %d times per second.%s', started.language, started.width, started.height, started.fps, buffers))
end

-- The frame time is the average time between the frames that reach the texture, smoothed over the last frames.
function FramesWithoutCopy:received()
    local now = haylen.elapsed()
    if self.last then
        self.interval = self.interval == 0 and now - self.last or self.interval * 0.9 + (now - self.last) * 0.1
    end
    self.last = now

    local stream = self.stream
    local copied = stream.copiedFrameCount
    local direct = stream.frameCount - copied
    self:set('readout', {text = string.format('Frames %d, without a copy %d, copied %d', stream.frameCount, direct, copied)})
    self:set('timing', {text = string.format('Frame time %.1f ms at %d by %d pixels', self.interval * 1000, stream.width, stream.height)})

    local arrived = stream.frameCount >= FramesWithoutCopy.framesToPass and 'pass' or 'waiting'
    self.results:set('frames', arrived, FramesWithoutCopy.framesName, string.format('%d frames reached the texture.', stream.frameCount))

    -- A graphics API that imports no buffer of the platform keeps copying every frame, which the test reports once it waited long enough.
    local judged = now - self.started >= FramesWithoutCopy.secondsToJudge
    local state = direct >= FramesWithoutCopy.directToPass and 'pass' or (judged and 'info' or 'waiting')
    local text = state == 'info' and 'The graphics API of this app imports no buffer of this platform, so the engine copies every frame.' or string.format('%d frames came without a copy and %d were copied before the app first drew the stream.', direct, copied)
    self.results:set('direct', state, FramesWithoutCopy.directName, text)
end

function FramesWithoutCopy:exit()
    if self.stream then
        demo.stopVideoAsync()
        ui.removeImage(FramesWithoutCopy.image)
    end
    FramesWithoutCopy.super.exit(self)
end

return FramesWithoutCopy
