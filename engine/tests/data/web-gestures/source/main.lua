-- The app of the gestures check of the web: a list that scrolls up and down with a button at its top, a shelf of tiles that scrolls sideways inside it and a slider, a touch stick beside the list and the empty rest of the screen, where the fingers of the app turn a camera. It logs where its nodes lie on the canvas, every tap, every move of the slider, every decision of the gesture arena and every finger that turns the camera with the lean of the stick at that moment, so `haylen engine test --target web` sees that the fingers of a browser reach the arena as a person moves them.
local input = require('haylen.input')
local log = require('haylen.log')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

-- The nodes whose places the driver presses, and the frames their places hold still before the app tells them.
local placed = {'first', 'tile-2', 'volume', 'stick'}
local stillFrames = 10
-- How far a finger of the app travels across before it turns the camera, in design units.
local turnDistance = 40

input.loadActions({actions = {{name = 'steer', type = 'vector', bindings = {'virtualStick:steer'}}}})

local rows = {ui.button{id = 'first', text = 'First', height = 80, onClick = function()
    log.info('The button "first" took a tap.')
end}}
local tiles = {}
for index = 1, 10 do
    tiles[index] = ui.button{id = 'tile-' .. index, text = 'Tile ' .. index, width = 160, height = 80, onClick = function()
        log.info(string.format('The button "tile-%d" took a tap.', index))
    end}
end
rows[#rows + 1] = ui.scroll{id = 'shelf', axis = 'horizontal', align = 'stretch', height = 90, ui.row{gap = 12, children = tiles}}
rows[#rows + 1] = ui.slider{id = 'volume', value = 0.5, align = 'stretch', onChange = function(event)
    log.info(string.format('The slider moved to %.2f.', event.value))
end}
for index = 1, 8 do
    rows[#rows + 1] = ui.button{id = 'row-' .. index, text = 'Row ' .. index, height = 80}
end

local gui = ui.mount(ui.row{padding = 24, gap = 48, alignItems = 'start',
    ui.scroll{id = 'list', width = 360, height = 480, ui.column{gap = 16, align = 'stretch', children = rows}},
    ui.touchStick{id = 'stick', action = 'steer', radius = 80, deadZone = 0},
})

local Check = {places = nil, still = 0, told = false, decisions = {}, turned = {}}

-- The middle of a node as shares of the width and height of the canvas, which the driver turns into a point of the page.
function Check.place(id)
    local bounds = gui:bounds(id)
    if not bounds then
        return nil
    end

    local x, y = viewport.toFramebuffer(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
    local width, height = window.framebufferSize()
    return string.format('%.4f and %.4f', x / width, y / height)
end

-- Tells the places of the nodes once they held still for a few frames, so the GUI laid out and the canvas took its size.
function Check.tellPlaces()
    local places = {}
    for index, id in ipairs(placed) do
        places[index] = Check.place(id)
        if not places[index] then
            return
        end
    end

    local joined = table.concat(places, ', ')
    Check.still = joined == Check.places and Check.still + 1 or 0
    Check.places = joined
    if Check.still < stillFrames then
        return
    end

    for index, id in ipairs(placed) do
        log.info(string.format('The node "%s" lies at %s of the canvas.', id, places[index]))
    end
    log.info('The gestures check is ready.')
    Check.told = true
end

function Check.tellDecisions()
    for _, decision in ipairs(ui.gestureDecisions()) do
        local key = string.format('%.6f:%d', decision.time, decision.pointer)
        if not Check.decisions[key] then
            Check.decisions[key] = true
            log.info(string.format('The arena decided "%s" for "%s" by "%s".', decision.gesture or 'nothing', decision.id or 'nothing', decision.reason))
        end
    end
end

-- A finger of the app that the UI does not use and that travels across turns the camera, and the stick keeps its own finger out of the fingers of the app wherever it slides.
function Check.tellTurns()
    local fingers = input.touches()
    for _, finger in ipairs(fingers) do
        if not Check.turned[finger.id] and not ui.usingPointer(finger.id) and math.abs(finger.x - finger.startX) > turnDistance then
            Check.turned[finger.id] = true
            local x, y = input.vector('steer')
            log.info(string.format('A finger turned the camera while the stick leaned %.2f, with %d of the fingers in the touches of the app.', math.sqrt(x * x + y * y), #fingers))
        end
        if finger.phase == 'ended' or finger.phase == 'cancelled' then
            Check.turned[finger.id] = nil
        end
    end
end

scene.push({
    update = function()
        if not Check.told then
            Check.tellPlaces()
        end
        Check.tellDecisions()
        Check.tellTurns()
    end,
})
