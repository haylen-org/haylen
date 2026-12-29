-- Counts the render passes that the frames of a test take in the automatic run of the headless player, whose device is the same on every machine. Every pass costs a modest GPU a load and a store of the pixels it covers, so a test whose frames take more passes on average than the bound of its dimension fails, unless its manifest names more with the reason.
local debug = require('haylen.debug')
local haylen = require('haylen')

local PassCount = haylen.class('PassCount')

PassCount.bounds = {['2d'] = 8, ['3d'] = 16, both = 16}

function PassCount:init(test)
    self.test = test
    self.passes = 0
    self.frames = 0
end

function PassCount:addFrame()
    if haylen.platform == 'headless' then
        self.passes = self.passes + debug.stats().rendering.passes
        self.frames = self.frames + 1
    end
end

-- Returns the sentence that says what is wrong, or nothing for a test within its bound.
function PassCount:problem()
    local bound = self.test.passes and self.test.passes.most or PassCount.bounds[self.test.dimension]
    local mean = self.passes / math.max(1, self.frames)
    if mean <= bound then
        return nil
    end
    return string.format('A frame takes %.1f render passes on average, and the bound of the test is %d. Draw what several masks, groups or targets hold in fewer of them.', mean, bound)
end

return PassCount
