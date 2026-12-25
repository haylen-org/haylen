-- The app of the clipboard check of the web: a button of the UI that writes the clipboard when the person presses it, as a copy button of an app does, a line that shows how the last write settled and a button that stops the app with an error, whose error screen copies its report. Once its button holds still, the app tells where the button lies, writes the clipboard once without an input of the person and logs and shows how each write settles, so `haylen engine test --target web` sees in Chrome, Firefox and Safari that a browser refuses a write without an input of the person and takes the one that a tap or a click on a button asks for. Firefox and Safari read the line and press the buttons through the mirror of the UI for screen readers, which names each of them. It also tells the files that fall on it, each with its name and its size, and the point of the drop.
local async = require('async')
local events = require('haylen.events')
local fs = require('fs')
local log = require('haylen.log')
local scene = require('haylen.scene')
local system = require('haylen.system')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local ClipboardCheck = {place = nil, still = 0, told = false}
-- The frames that the place of the button holds still before the app tells it.
ClipboardCheck.stillFrames = 10

-- Writes the clipboard and logs how the write settles, under the name that the driver follows.
function ClipboardCheck.write(name, text)
    async.spawn(function()
        local _, message, failure = system.writeClipboardAsync(text):await()
        if failure then
            log.info(string.format('The write of "%s" failed with "%s": %s', name, failure.code, message))
            ClipboardCheck.show(string.format('The write of "%s" failed with "%s".', name, failure.code))
            return
        end
        log.info(string.format('The write of "%s" reached the clipboard.', name))
        ClipboardCheck.show(string.format('The write of "%s" reached the clipboard.', name))
    end)
end

local gui = ui.mount(ui.column{padding = 48, gap = 32, align = 'center',
    ui.label{id = 'outcome', text = 'Nothing was written yet.'},
    ui.button{id = 'copy', text = 'Copy', width = 240, height = 96, onClick = function()
        ClipboardCheck.write('button', 'Copied by the button of the app.')
    end},
    ui.button{id = 'stop', text = 'Stop the app', width = 240, height = 96, onClick = function()
        error('The clipboard check stops the app.')
    end},
})

-- Shows how the last write settled in the line of the app, which the mirror of the UI names for Firefox and Safari.
function ClipboardCheck.show(text)
    gui:set('outcome', {text = text})
end

-- The middle of the button as shares of the width and height of the canvas, which the driver turns into a point of the page.
function ClipboardCheck.findPlace()
    local bounds = gui:bounds('copy')
    if not bounds then
        return nil
    end

    return ClipboardCheck.describePlace(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
end

-- A point of the design as shares of the width and height of the canvas.
function ClipboardCheck.describePlace(designX, designY)
    local x, y = viewport.toFramebuffer(designX, designY)
    local width, height = window.framebufferSize()
    return string.format('%.4f and %.4f', x / width, y / height)
end

events.on('filesDropped', function(drop)
    async.spawn(function()
        local files = {}
        for index, file in ipairs(drop.files) do
            files[index] = string.format('"%s" of %d bytes', file.name, fs.stat(file.path):await().size)
        end
        log.info(string.format('The drop of %s fell at %s of the canvas.', table.concat(files, ' and '), ClipboardCheck.describePlace(drop.x, drop.y)))
    end)
end)

-- Tells the place of the button once it held still for a few frames, so the GUI laid out and the canvas took its size, and then writes the clipboard without an input of the person.
function ClipboardCheck.tellPlace()
    local place = ClipboardCheck.findPlace()
    if not place then
        return
    end

    ClipboardCheck.still = place == ClipboardCheck.place and ClipboardCheck.still + 1 or 0
    ClipboardCheck.place = place
    if ClipboardCheck.still < ClipboardCheck.stillFrames then
        return
    end

    log.info(string.format('The button "copy" lies at %s of the canvas.', place))
    ClipboardCheck.told = true
    ClipboardCheck.write('start', 'Written without an input of the person.')
    log.info('The clipboard check is ready.')
end

scene.push({
    update = function()
        if not ClipboardCheck.told then
            ClipboardCheck.tellPlace()
        end
    end,
})
