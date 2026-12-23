-- The chair as a 3D file in a sheet: it writes the chair with the choices of the person into a GLB file in the storage of the app as soon as it shows, with a spinner and a way to cancel, and then tells where the file is, or why it was not written. On a computer the person copies the path of the file and opens it in any program that reads glTF, while other devices keep the storage of an app to the app alone, which the sheet says.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local storage = require('haylen.storage')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Shell = require('shell')
local Style = require('style')

local Save = haylen.class('Save', ui.Screen)

-- The file in the storage of the app, which every save replaces.
Save.path = 'exports/dune-lounge-chair.glb'

-- The systems that let the person open the storage of an app, by the names of `system.info`.
Save.openSystems = {macOs = true, windows = true, linux = true}

-- What the sheet says about the file where the person cannot open the storage of the app.
Save.closedStorage = {
    web = 'The browser keeps the file in the storage of this page, which no other program can open.',
    tvOs = 'The Apple TV keeps the file in the storage of this app, which no other app can open, and may clear it when it needs room.',
}
Save.closedDevice = 'This device keeps the file in the storage of this app, which no other app can open.'

function Save:init()
    self.state = 'writing'
    self.message = 'Writing the chair with your choices.'
end

function Save:build()
    local space = Style.space
    return ui.column{gap = space.m, padding = space.l,
        ui.label{text = 'Save as a 3D file', font = 'heading'},
        ui.row{gap = space.s, alignItems = 'center',
            ui.busyIndicator{id = 'busy', size = 32},
            ui.label{id = 'message', text = self.message, grow = 1},
        },
        ui.label{id = 'place', text = '', color = 'textMuted', visible = false},
        ui.row{gap = space.xs, wrap = true,
            ui.button{id = 'close', text = 'Cancel', autofocus = true, onClick = function()
                self:close()
            end},
            ui.button{id = 'copy', text = 'Copy the path', variant = 'primary', visible = false, onClick = function()
                self:copyPath()
            end},
            ui.button{id = 'retry', text = 'Try again', variant = 'primary', visible = false, onClick = function()
                self:write()
            end},
        },
    }
end

function Save:appeared()
    self:write()
end

-- Writes the chair of the showroom. The call ends with the sheet, or with its button "Cancel", which closes the sheet once the call gave up.
function Save:write()
    self.cancellation = haylen.newCancellation()
    self:show('writing', 'Writing the chair with your choices.')
    self.gui:command('close', 'focus')
    haylen.spawn(function()
        local saved, message, failure = graphics3d.writeModelAsync(Shell.showroom.chair.root, Save.path, {owner = self, cancel = self.cancellation}):await()
        if saved then
            self:showPlace()
            return
        end
        if failure and failure.code == 'cancelled' then
            self.presentation:dismiss()
            return
        end
        self:show('failed', 'The chair was not saved. ' .. message)
    end, {owner = self})
end

-- Shows the state of the file, "writing", "saved" or "failed", with what the sheet says about it.
function Save:show(state, message)
    self.state = state
    self.message = message
    self.gui:set('busy', {visible = state == 'writing'})
    self.gui:set('message', {text = message})
    self.gui:set('close', {text = state == 'writing' and 'Cancel' or 'Done'})
    self.gui:set('retry', {visible = state == 'failed'})
end

-- Tells where the file is, with the whole path where the person can open it.
function Save:showPlace()
    local os = system.info().os
    if not Save.openSystems[os] then
        self:show('saved', 'The chair is saved. ' .. (Save.closedStorage[os] or Save.closedDevice))
        return
    end
    self.place = storage.root() .. '/' .. Save.path
    self:show('saved', 'The chair is saved. Open the file in any program that reads glTF.')
    self.gui:set('place', {text = self.place, visible = true})
    self.gui:set('copy', {visible = true})
end

function Save:copyPath()
    haylen.spawn(function()
        local _, problem = system.writeClipboardAsync(self.place, {owner = self}):await()
        if problem then
            Shell.notify(problem, 'warning')
            return
        end
        Shell.notify('The path of the file is on the clipboard.')
    end, {owner = self})
end

function Save:close()
    if self.state == 'writing' then
        self.cancellation:cancel()
        return
    end
    self.presentation:dismiss()
end

return Save
