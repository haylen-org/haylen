-- Rows of results that run named checks inside a task of the test: a check passes with the text its body returns and fails with the error its body raises. It also waits on calls of the bridge.
local haylen = require('haylen')
local json = require('json')
local bridge = require('haylen.bridge')
local timer = require('haylen.timer')

local Results = require('harness.results')

local Checks = haylen.class('Checks', Results)

-- Runs `body` inside the task of the caller, so it may wait on promises, and returns whether it passed. A failure shows its message without the place in the source that raised it, and a failure of the bridge that `Checks.await` raises shows its `message`.
function Checks:run(name, body)
    self:set(name, 'waiting', name, '')
    local ok, result = pcall(body)
    local detail = type(result) == 'table' and tostring(result.message) or tostring(result or '')
    if not ok then
        detail = detail:gsub('^[%w%./%-]+:%d+: ', '')
    end
    self:set(name, ok and 'pass' or 'fail', name, detail)
    return ok
end

-- Fails every check of `names` with the same reason, such as the checks that need a library that did not load.
function Checks:failEach(names, reason)
    for _, name in ipairs(names) do
        self:set(name, 'fail', name, reason)
    end
end

function Checks:skip(name, reason)
    self:set(name, 'skip', name, reason)
end

-- Raises an error that names what was expected when a value differs.
function Checks.expect(value, expected, what)
    if value ~= expected then
        error(string.format('The value of %s is "%s" instead of "%s".', what, tostring(value), tostring(expected)), 2)
    end
    return value
end

-- Writes a value from the bridge as JSON, the form it crossed the bridge in.
function Checks.json(value)
    if value == nil then
        return 'null'
    end
    return json.encode(value)
end

-- Waits for the promise of a bridge call inside a task and returns its result, raising its failure `{code, message, data}` when it fails.
function Checks.await(promise)
    local result, _, failure = promise:await()
    if failure then
        error(failure, 0)
    end
    return result
end

-- Calls a bridge method and waits for its result inside a task, raising its failure when it fails.
function Checks.call(method, params, options)
    return Checks.await(bridge.callAsync(method, params, options))
end

-- Waits inside a task until `condition` holds, checking every 10 milliseconds for at most `seconds`, and returns whether it held.
function Checks.waitFor(condition, seconds)
    for _ = 1, seconds * 100 do
        if condition() then
            return true
        end
        timer.waitAsync(0.01):await()
    end
    return condition()
end

return Checks
