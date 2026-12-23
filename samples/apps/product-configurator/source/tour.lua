-- The automatic run of the headless platform: it turns the camera to each side, opens the fabrics and picks one, changes the legs and the arms, hides and shows the notes, saves the chair as a 3D file, reviews the order and puts the chair in the cart, asks before starting over and keeps the choices, then starts over, logs each step and quits, so an unattended run checks every path of the app.
local haylen = require('haylen')
local log = require('haylen.log')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Product = require('product')
local Shell = require('shell')

local Tour = {}

Tour.interval = 1.5

-- Opens the choices of a part from the options and picks one of them.
function Tour.choose(partId, choiceId)
    Shell.stack.top:openPart(partId)
    Shell.stack.top:pick(choiceId)
end

-- Closes the sheet of the 3D file, whose chair has to be in the storage by now.
function Tour.closeSaved()
    if Shell.saveScreen.state ~= 'saved' then
        error(Shell.saveScreen.message)
    end
    Shell.saveSheet:dismiss()
end

-- Each step has its name, what it does and, where its work takes frames of its own, whether that work ended, which the next step waits for.
function Tour.steps()
    return {
        {'Show the chair', function() end},
        {'Look from the side', function() Shell.showroom:lookFrom('side') end},
        {'Look from above', function() Shell.showroom:lookFrom('above') end},
        {'Look from the front', function() Shell.showroom:lookFrom('front') end},
        {'Pick the moss velvet', function() Tour.choose('fabric', 'moss') end},
        {'Back to the options', function() ui.goBack() end},
        {'Pick the brushed brass legs', function() Tour.choose('finish', 'brass') end},
        {'Back to the options', function() ui.goBack() end},
        {'Give the arms the finish of the legs', function() Tour.choose('arms', 'matching') end},
        {'Take the arms away', function() Shell.stack.top:pick('none') end},
        {'Back to the options', function() ui.goBack() end},
        {'Hide the notes', function() Shell.stack.top:setNotesShown(false) end},
        {'Show the notes', function() Shell.stack.top:setNotesShown(true) end},
        {'Save the chair as a 3D file', function() Shell.save() end, function() return Shell.saveScreen.state ~= 'writing' end},
        {'Close the saved chair', Tour.closeSaved},
        {'Review the order', function() Shell.review() end},
        {'Add the chair to the cart', function() Shell.reviewSheet:dismiss({result = 'cart'}) end},
        {'Ask before starting over', function() Shell.confirmReset() end},
        {'Keep the choices', function() Shell.resetAlert:dismiss({result = 'keep'}) end},
        {'Start over', function() Product.reset() end},
    }
end

function Tour.start()
    local steps = Tour.steps()
    local index = 0
    timer.every(Tour.interval, function()
        local ended = index > 0 and steps[index][3]
        if ended and not ended() then
            return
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
