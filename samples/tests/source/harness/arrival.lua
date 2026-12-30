-- The page between the menu and a test while the content of its category downloads, which happens on the web, where the page brings each category once a person opens it. It gives way to the test, or says why the content did not come, such as a device without a connection, and goes back to the list or tries again.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local categoryContent = require('harness.category-content')
local navigation = require('harness.navigation')

local Arrival = haylen.class('Arrival')

Arrival.megabyte = 1024 * 1024

function Arrival:init(test)
    self.test = test
end

function Arrival:enter()
    window.setBackLeavesApp(false)
    local category = self.test.category
    self.gui = ui.mount(ui.column{
        padding = {32, 48},
        gap = 24,
        onCancel = navigation.back,
        ui.row{gap = 24, align = 'start',
            ui.button{id = 'back', text = 'Back', onClick = navigation.back},
            ui.pageHeader{title = string.format('%s  %s', self.test.code, self.test.title), caption = string.format('The content of the category "%s" comes to the device the first time that one of its tests opens.', category.title), grow = 1},
        },
        ui.progress{id = 'progress', value = 0},
        ui.label{id = 'status', text = 'Downloading.', color = 'textMuted'},
        ui.row{ui.button{id = 'retry', text = 'Try again', visible = false, onClick = function() self:bring() end}},
    }, {owner = self})
    self.gui:command('back', 'focus')
    self:bring()
end

function Arrival:bring()
    self.gui:set('retry', {visible = false})
    self.gui:set('status', {text = 'Downloading.', color = 'textMuted'})
    haylen.spawn(function()
        local arrived, reason = categoryContent.bring(self.test.category, function(progress) self:show(progress) end)
        if arrived then
            scene.replace(navigation.testScene(self.test), navigation.transition)
            return
        end
        self.gui:set('status', {text = reason, color = 'dangerText'})
        self.gui:set('retry', {visible = true})
        self.gui:command('retry', 'focus')
    end, {owner = self})
end

function Arrival:show(progress)
    self.gui:set('progress', {value = progress.receivedBytes / progress.totalBytes})
    self.gui:set('status', {text = string.format('Downloaded %.1f of %.1f MB.', progress.receivedBytes / Arrival.megabyte, progress.totalBytes / Arrival.megabyte)})
end

return Arrival
