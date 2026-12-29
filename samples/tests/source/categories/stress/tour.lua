-- The tour of a stress test while the automatic run plays it, on the headless player and in a window alike: it takes the test through every load of its panel, one step after the other within the time the run gives each test, and logs the frame numbers of each step with the code of the test, so an unattended run checks every path of the test.
local debugging = require('haylen.debug')
local haylen = require('haylen')
local timer = require('haylen.timer')

local runner = require('harness.runner')

local Tour = haylen.class('Tour')

-- The steps share this part of the seconds that the run gives a test, so the last step still runs a while before the next test.
Tour.share = 0.7

-- Whether the automatic run plays `test`.
function Tour.wanted(test)
    return runner.current == test
end

-- Runs the functions of `steps` in order while `test` lives, each returning the text that describes the load it set.
function Tour:init(test, steps)
    self.test = test
    self.steps = steps
    self.index = 0
    self.timer = timer.every(runner.seconds * Tour.share / #steps, function() self:next() end, {owner = test, processMode = 'always', unscaled = true})
end

function Tour:next()
    if self.index > 0 then
        local frame = debugging.stats().frame
        self.test:log('Step %d of %d, %s: average frame %.2f ms, one percent low %.2f ms.', self.index, #self.steps, self.described, frame.average * 1000, frame.onePercentLow * 1000)
    end
    self.index = self.index + 1
    local step = self.steps[self.index]
    if not step then
        self.timer:cancel()
        return
    end
    self.described = step()
end

return Tour
