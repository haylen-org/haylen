-- The automatic run of the headless platform: it walks to pieces along the hall, taps what the middle of the view shows, changes the finishes and the motion, logs each step and quits, so an unattended run checks the visit on a flat screen.
local haylen = require('haylen')
local log = require('haylen.log')
local timer = require('haylen.timer')

local Collection = require('collection')
local Shell = require('shell')

local Tour = {}

Tour.interval = 2

-- Fails the run unless the bar shows the piece that the person went to.
function Tour.expect(piece)
    if Shell.piece ~= piece then
        error(string.format('The bar shows "%s" while the person visits "%s".', Shell.piece.name, piece.name))
    end
end

-- Taps the middle of the view, where the piece before the person stands, and fails the run unless the tap turned its motion around.
function Tour.tapPiece(piece)
    local area = Shell.gui:bounds('hall')
    local moving = Collection.isMoving(piece)
    Shell.walk:tap(area.x + area.width / 2, area.y + area.height / 2)
    if Collection.isMoving(piece) == moving then
        error(string.format('A tap on "%s" changed nothing.', piece.name))
    end
end

-- Each step has its name, what it does and, for a step that goes somewhere, the piece that the next step finds the person at.
function Tour.steps()
    local tower, rings, _, stones = table.unpack(Collection.pieces)
    return {
        {'Go to the first piece', function() Shell.go(tower) end, tower},
        {'Change its finish', function() Collection.pickNext(tower) end},
        {'Stop it with a tap', function() Tour.tapPiece(tower) end},
        {'Go to the next piece', function() Shell.go(Collection.neighbor(tower, 1)) end, rings},
        {'Pick its last finish', function() Collection.pick(rings, 'ink') end},
        {'Go around the end of the hall to the last piece', function() Shell.go(Collection.neighbor(tower, -1)) end, stones},
        {'Start the first piece again', function() Collection.toggle(tower) end},
    }
end

function Tour.start()
    local steps = Tour.steps()
    local index = 0
    timer.every(Tour.interval, function()
        local arrived = index > 0 and steps[index][3]
        if arrived then
            Tour.expect(arrived)
        end
        index = index + 1
        if index > #steps then
            log.info('The tour finished.')
            haylen.quit()
            return
        end
        log.info(string.format('Step %d of %d: %s.', index, #steps, steps[index][1]))
        steps[index][2]()
    end, {owner = Tour})
end

return Tour
