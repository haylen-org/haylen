-- The app group of the project: a folder that the app shares with its extensions and with the other apps of its developer. The test writes a note there and reads it back, and the widget of the plugin "native-demo" shows the same note on the Home Screen of an iPhone or an iPad.
local haylen = require('haylen')
local storage = require('haylen.storage')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local AppGroup = haylen.class('AppGroup', Test)

AppGroup.code = [[
-- "haylen.json" lists the group in "storage.appGroups".
local shared = storage.shared('group.com.haylen.app.tests')
shared:writeText('widget/note.txt', 'Buy bread')
print(shared:readText('widget/note.txt'))]]

AppGroup.group = 'group.com.haylen.app.tests'
AppGroup.file = 'widget/note.txt'
AppGroup.check = 'The app group keeps the note'

function AppGroup:init(entry)
    AppGroup.super.init(self, entry)
    self.results = Results(entry.code)
    self.notes = 0
end

function AppGroup:enter()
    -- Mac Catalyst apps run the iOS platform on a Mac, where the apps that this machine builds hold no signing profile.
    local asks = system.info().os == 'macOs'
    self:frame{
        hint = haylen.platform == 'ios' and not asks and 'Add the widget "Note" of the app to the Home Screen, which shows the note of this test.' or 'Press the button to write another note into the folder of the group.',
        focus = not asks and 'write' or nil,
        controls = {
            ui.button{id = 'write', text = 'Write another note', enabled = not asks, onClick = function() self:write() end},
            ui.label{text = string.format('The group "%s" is a folder that the app shares with its widgets and extensions and with the other apps of its developer that list it.', AppGroup.group), color = 'textMuted', font = 'caption'},
        },
        content = {self.results:view()},
    }
    self.results:show(self.gui)
    if asks then
        self.results:set('kept', 'skip', AppGroup.check, 'macOS asks the person before an app without a signing profile of the group reaches its folder.')
        return
    end
    self:write()
end

-- Every note is a new one, so a widget that shows it read the file that this test wrote.
function AppGroup:write()
    self.notes = self.notes + 1
    local note = string.format('Note %d of %s', self.notes, os.date('%H:%M:%S'))
    local shared = storage.shared(AppGroup.group)
    shared:writeText(AppGroup.file, note)
    local kept = shared:readText(AppGroup.file)
    self.results:set('kept', kept == note and 'pass' or 'fail', AppGroup.check, string.format('The file "%s" says "%s".', AppGroup.file, kept))
end

return AppGroup
