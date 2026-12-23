-- The files of a type that a plugin declares open the app. The contribution "fileType" of "native-demo" gives the system the type of its notes, text files that end in ".demonote", and the engine publishes each note that opens the app as `fileOpened`, with the path of a file that the app reads and the name that the person knows.
local events = require('haylen.events')
local fs = require('fs')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local OpenedFiles = haylen.class('OpenedFiles', Test)

OpenedFiles.code = [[
events.on('fileOpened', function(file)
  haylen.spawn(function()
    local text = fs.readFile(file.path):await()
    print(file.name, text)
  end, {owner = self})
end, {owner = self})]]

OpenedFiles.extension = '.demonote'
OpenedFiles.check = 'A file opens the app'

-- How a person opens a note with the app on each platform.
OpenedFiles.ways = {
    ios = 'Open the note in the Files app, or share it with the app.',
    macos = 'Open the note in the Finder.',
    android = 'Open the note in the Files app.',
    windows = 'Open the note in the Explorer, once "haylen app run --target windows" registered the type.',
    linux = 'Open the note in the file manager, once "haylen app run --target linux" registered the type.',
    web = 'Install the site as an app in a browser of a computer, and open the note with it.',
}

function OpenedFiles:init(entry)
    OpenedFiles.super.init(self, entry)
    self.results = Results(entry.code)
    self.opened = 0
end

function OpenedFiles:enter()
    self:frame{
        hint = 'Open a note while this test shows.',
        controls = {
            ui.label{text = 'The plugin declares the type of its notes in the contribution "fileType" of "plugin.json", which every backend gives to its system: the document types of Apple platforms, the intent filters of Android, the registry of Windows, the shared MIME types of Linux and the file handlers of an installed web app.', color = 'textMuted', font = 'caption'},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.card{grow = 1, align = 'stretch', gap = 16, justify = 'center',
                    ui.icon{image = 'plugins/file.svg', size = 112, color = 'accentText', align = 'center'},
                    ui.label{text = 'To try it', font = 'heading', textAlign = 'center', align = 'stretch'},
                    ui.label{text = string.format('Save a text file whose name ends in "%s", such as "island%s".', OpenedFiles.extension, OpenedFiles.extension), color = 'textMuted', textAlign = 'center', align = 'stretch'},
                    ui.label{text = OpenedFiles.ways[haylen.platform], color = 'textMuted', textAlign = 'center', align = 'stretch'},
                },
                self.results:view('Opened files', {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)
    self.results:set('opened', 'waiting', OpenedFiles.check, 'No file has opened the app yet.')
    events.on('fileOpened', function(file)
        haylen.spawn(function()
            self:read(file)
        end, {owner = self})
    end, {owner = self})
end

-- Reads the note through its path, as an app does, and shows its first line.
function OpenedFiles:read(file)
    local text, reason = fs.readFile(file.path):await()
    if not text then
        self.results:set('opened', 'fail', OpenedFiles.check, string.format('The file "%s" cannot be read: %s', file.name, reason))
        return
    end
    self.opened = self.opened + 1
    self.results:set('opened', 'pass', OpenedFiles.check, string.format('Files: %d. The file "%s" says "%s".', self.opened, file.name, text:match('[^\r\n]*')))
end

return OpenedFiles
