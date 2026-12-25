-- The files that the person drags from the system and drops on the window reach the app together as `filesDropped`, each with a path that the app reads and the name that the person knows, and with the point of the design where they fell.
local events = require('haylen.events')
local fs = require('fs')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local DroppedFiles = haylen.class('DroppedFiles', Test)

DroppedFiles.code = [[
events.on('filesDropped', function(drop)
  haylen.spawn(function()
    for _, file in ipairs(drop.files) do
      local info = fs.stat(file.path):await()
      print(file.name, info.size, drop.x, drop.y)
    end
  end, {owner = self})
end, {owner = self})]]

function DroppedFiles:enter()
    self:frame{
        hint = 'Drag files from the system over the window and drop them, two or more at once too.',
        content = {
            ui.panel{grow = 1, align = 'stretch', gap = 12,
                ui.sectionTitle{id = 'point', text = 'No file fell on the app yet'},
                ui.scroll{grow = 1, height = 0, ui.list{id = 'files', items = {}}},
            },
        },
    }
    events.on('filesDropped', function(drop)
        haylen.spawn(function() self:show(drop) end, {owner = self})
    end, {owner = self})
end

function DroppedFiles:show(drop)
    local items = {}
    for index, file in ipairs(drop.files) do
        items[index] = {id = 'file-' .. index, text = file.name, caption = DroppedFiles.describe(file)}
    end
    self:log('Dropped %d files at %.0f, %.0f.', #items, drop.x, drop.y)
    self:set('point', {text = string.format('Files: %d, dropped at %.0f, %.0f', #items, drop.x, drop.y)})
    self:set('files', {items = items})
end

function DroppedFiles.describe(file)
    local info, reason = fs.stat(file.path):await()
    if not info then
        return 'The app cannot read it: ' .. reason
    end
    return info.isDir and 'A folder' or string.format('%d bytes', info.size)
end

return DroppedFiles
