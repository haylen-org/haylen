-- Tells whether a test did what it shows once the automatic run gave it its time: it passed, it failed with the sentence of what did not happen, or it did not run, such as a test of a server that the device does not reach. It reads what the test expects through `Test:expect` and the rows of its checks.
local haylen = require('haylen')

local Verdict = haylen.class('Verdict')

-- How long the plain connection to a server may take that tells whether the server answers the device at all.
Verdict.serverMilliseconds = 5000

-- The scene is the test that plays, and the owner ends the question to a server with the run.
function Verdict:init(scene, owner)
    self.scene = scene
    self.owner = owner
    self.problem = nil
    self.rest = ''
    self.reason = nil
end

-- Asks every expectation that is still open once per frame, so one that holds for a single frame counts.
function Verdict:update(dt)
    for _, expectation in ipairs(self.scene.expectations) do
        if not expectation.settled and not expectation.asking then
            self:ask(expectation, dt)
        end
    end
end

function Verdict:ask(expectation, dt)
    local happened, detail = expectation.check(expectation.elapsed)
    expectation.elapsed = expectation.elapsed + dt
    if happened then
        expectation.settled = true
        expectation.met = true
        return
    end
    if expectation.elapsed < expectation.seconds then
        return
    end

    expectation.message = string.format('%s The test waited %g seconds.%s', expectation.failure, expectation.seconds, detail and ' ' .. detail or '')
    if not expectation.server then
        expectation.settled = true
        return
    end
    expectation.asking = true
    haylen.spawn(function()
        expectation.unreachable = Verdict.unreachable(expectation.server)
        expectation.settled = true
    end, {owner = self.owner})
end

-- Returns the sentence that says why the device cannot reach the server of an address, or nothing when the server answers, so what failed then failed in the app. A plain TCP connection tells it, which a page of a browser cannot open.
function Verdict.unreachable(address)
    if haylen.networkState() == 'offline' then
        return 'The device has no network, and the test needs a server of the internet.'
    end
    if haylen.platform == 'web' then
        return nil
    end
    local scheme, host, port = address:match('^(%a+)://([^/:]+):?(%d*)')
    port = tonumber(port) or ((scheme == 'https' or scheme == 'wss') and 443 or 80)
    local client, failure = require('socket').tcp.connect(host, port, {timeoutMs = Verdict.serverMilliseconds}):await()
    if client then
        client:close()
        return nil
    end
    return string.format('The server "%s" does not answer this device: %s', host, tostring(failure))
end

-- Whether something that the test does by itself is still on its way.
function Verdict:isOpen()
    return self:isExpecting() or (self.scene.notRunReason == nil and self:waitingRow() ~= nil)
end

-- Whether an expectation is still inside the time that the test gave it, which may be longer than the time that the run gives a test.
function Verdict:isExpecting()
    if self.scene.notRunReason then
        return false
    end
    for _, expectation in ipairs(self.scene.expectations) do
        if not expectation.settled then
            return true
        end
    end
    return false
end

function Verdict:waitingRow()
    local results = self.scene.results
    return results and results:first('waiting')
end

-- Decides, once the time of the test ended: `problem` holds the sentence of what did not happen, and `reason` why the test did not run.
function Verdict:conclude()
    self.rest = self:describeRest()
    self.reason = self.scene.notRunReason
    if self.reason then
        return
    end
    local met = 0
    for _, expectation in ipairs(self.scene.expectations) do
        if expectation.met then
            met = met + 1
        elseif expectation.unreachable then
            self.reason = expectation.unreachable
        else
            self.problem = expectation.message
            return
        end
    end
    local waiting = self:waitingRow()
    if waiting then
        self.problem = string.format('The check "%s" never came to an end. %s', waiting.name, waiting.detail)
        return
    end
    if not self.reason and met == 0 then
        self.reason = self:idleReason()
    end
end

-- Whether the test tells nothing about itself, so the run knows only that it opened and drew without an error.
function Verdict:onlyShows()
    local results = self.scene.results
    return #self.scene.expectations == 0 and (results == nil or #results.rows == results:count('info'))
end

-- What the line of a test that passed adds in the log, so nobody takes a test that opened for one that was checked.
function Verdict:describeRest()
    if self:onlyShows() then
        return ' without an error, and what it shows is for a person to judge'
    end
    local results = self.scene.results
    local waiting = results and results:count('person') or 0
    if waiting == 0 then
        return ''
    end
    return waiting == 1 and ', and 1 check waits for a person' or string.format(', and %d checks wait for a person', waiting)
end

-- The reason of a test all of whose checks do not apply here or wait for a person, or nothing for a test that checked something or has no checks.
function Verdict:idleReason()
    local results = self.scene.results
    if not results or results:count('pass') + results:count('fail') > 0 then
        return nil
    end
    local row = results:first('person')
    if row then
        return string.format('The check "%s" waits for a person. %s', row.name, row.detail)
    end
    row = results:first('skip')
    return row and row.detail
end

return Verdict
