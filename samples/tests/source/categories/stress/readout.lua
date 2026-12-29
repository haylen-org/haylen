-- The readout at the top of the panel of every stress test: the graphics API that draws the app, the frame times, the frames per second, the time the GPU took for a frame and the draw calls of the engine, then the counts of the test, refreshed four times per second so the numbers stay readable.
local debugging = require('haylen.debug')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Readout = haylen.class('Readout')

Readout.interval = 0.25
Readout.frameRows = {
    {id = 'graphicsApi', label = 'Graphics API'},
    {id = 'frameTime', label = 'Last frame'},
    {id = 'averageTime', label = 'Average frame'},
    {id = 'lowTime', label = 'One percent low'},
    {id = 'frameRate', label = 'Frames per second'},
    {id = 'gpuTime', label = 'GPU time'},
    {id = 'drawCalls', label = 'Draw calls'},
}

-- The names that the readout shows for the graphics APIs of `haylen.graphicsApi`.
Readout.apiNames = {
    metal = 'Metal', direct3D12 = 'Direct3D 12', direct3D11 = 'Direct3D 11', vulkan = 'Vulkan', openGl = 'OpenGL',
    openGlEs = 'OpenGL ES', webGl2 = 'WebGL 2', webGpu = 'WebGPU', none = 'None',
}

-- Writes a whole number with a comma between every three digits, such as "20,000".
function Readout.count(value)
    local digits = tostring(math.floor(value)):reverse():gsub('(%d%d%d)', '%1,'):reverse()
    return (digits:gsub('^,', ''))
end

function Readout.milliseconds(value)
    return string.format('%.2f ms', value)
end

-- Returns the milliseconds that the profiler scope `name` took in the last frame, or 0 when it did not run.
function Readout.scope(name)
    for _, scope in ipairs(debugging.frame().scopes) do
        if scope.name == name then
            return scope.time * 1000
        end
    end
    return 0
end

-- Makes the readout of `test`, whose `rows` of counts follow the rows of the frame as `{id, label}` tables. The node of the readout goes into the panel of the test.
function Readout:init(test, rows)
    self.test = test
    self.elapsed = Readout.interval
    self.shown = {}
    local lines = {}
    for _, list in ipairs({Readout.frameRows, rows}) do
        for _, row in ipairs(list) do
            lines[#lines + 1] = ui.row{gap = 12,
                ui.label{text = row.label, font = 'caption', color = 'textMuted', grow = 1, wrap = false},
                ui.label{id = row.id, text = '', font = 'caption', textAlign = 'end', wrap = false},
            }
        end
    end
    self.node = ui.column{gap = 2, children = lines}
end

-- Changes a property of a node of the frame only when its value differs from the one it shows, and returns whether it changed it.
function Readout:set(id, key, value)
    local shownKey = id .. '.' .. key
    if self.shown[shownKey] == value then
        return false
    end
    self.shown[shownKey] = value
    self.test.gui:set(id, {[key] = value})
    return true
end

function Readout:show(id, text)
    return self:set(id, 'text', text)
end

-- Forgets what the nodes show, after the test built them again.
function Readout:forget()
    self.shown = {}
end

-- Counts the time since the last refresh and, once the interval passed, shows the numbers of the frame and returns `true`, so the test shows its own rows. The statistics of the engine stay in `stats`, and the seconds since the refresh before it in `span`, until the next refresh.
function Readout:update(dt)
    self.elapsed = self.elapsed + dt
    if self.elapsed < Readout.interval or not self.test.gui then
        return false
    end
    self.span, self.elapsed = self.elapsed, 0
    local stats = debugging.stats()
    local frame = stats.frame
    local gpu = debugging.frame().gpuTime
    self:show('graphicsApi', Readout.apiNames[haylen.graphicsApi])
    self:show('frameTime', Readout.milliseconds(frame.time * 1000))
    self:show('averageTime', Readout.milliseconds(frame.average * 1000))
    self:show('lowTime', Readout.milliseconds(frame.onePercentLow * 1000))
    self:show('frameRate', string.format('%.0f', frame.fps))
    self:show('gpuTime', gpu and Readout.milliseconds(gpu * 1000) or 'Not measured')
    self:show('drawCalls', Readout.count(stats.rendering.drawCalls))
    self.stats = stats
    return true
end

return Readout
