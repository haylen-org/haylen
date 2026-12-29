local async = require('async')
local haylen = require('haylen')
local input = require('haylen.input')

-- Uses an app as a person does. Every step follows the frames that the app played, so a busy machine only makes it slower.
local Person = {rest = 5, rests = 2000}

-- Runs the steps and quits the app. Each step waits for a bounded time, so a test always ends.
function Person.play(steps)
    async.run(function()
        steps()
        haylen.quit()
    end)
end

function Person.expect(value, message)
    if not value then
        error(message, 0)
    end
    return value
end

-- Waits until the function returns a value and returns it. It counts its rests, since an app may play its frames faster than the clock of the system runs.
function Person.wait(what, find)
    for _ = 1, Person.rests do
        local value = find()
        if value then
            return value
        end
        async.sleep(Person.rest):await()
    end
    error(string.format('The app did not show this in time: %s.', what), 0)
end

function Person.frames(count)
    local last = haylen.frameIndex() + count
    Person.wait('its next frames', function() return haylen.frameIndex() >= last end)
end

-- Returns the middle of a control once it stood still for a few frames, such as after a sheet slid in.
function Person.find(gui, id)
    local x, y, still = nil, nil, 0
    Person.wait(string.format('the control "%s" at rest', id), function()
        Person.frames(1)
        local bounds = gui:bounds(id)
        if not bounds or bounds.width <= 0 then
            return false
        end

        local middleX, middleY = bounds.x + bounds.width / 2, bounds.y + bounds.height / 2
        still = middleX == x and middleY == y and still + 1 or 0
        x, y = middleX, middleY
        return still >= 5
    end)
    return x, y
end

function Person.click(gui, id)
    local x, y = Person.find(gui, id)
    input.emit({{type = 'mouseMove', x = x, y = y}})
    Person.frames(2)
    input.emit({{type = 'mouseDown', button = 'left', x = x, y = y}})
    Person.frames(2)
    input.emit({{type = 'mouseUp', button = 'left', x = x, y = y}})
    Person.frames(2)
end

function Person.press(key, seconds)
    input.emit({{type = 'keyDown', key = key}})
    async.sleep(math.floor((seconds or 0) * 1000)):await()
    Person.frames(2)
    input.emit({{type = 'keyUp', key = key}})
    Person.frames(2)
end

-- Types letters of ASCII into a field once it has the focus.
function Person.type(gui, id, text)
    Person.wait(string.format('the field "%s" with the focus', id), function() return gui:states(id).focused end)
    Person.frames(2)
    for letter in text:gmatch('.') do
        input.emit({{type = 'character', character = letter}})
        Person.frames(1)
    end
end

return Person
