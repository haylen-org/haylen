-- The options of the chair: its name and price, a row for each part with the choice that the person picked, which opens the choices of that part, the sides that the camera looks from, the notes on the chair, the chair in the room of the person where the device sees it, the chair as a 3D file, and the way back to the chair as it comes.
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Product = require('product')
local Shell = require('shell')
local Style = require('style')

local Overview = haylen.class('Overview', ui.Screen)

Overview.views = {{id = 'front', text = 'Front'}, {id = 'side', text = 'Side'}, {id = 'above', text = 'Above'}}

function Overview:build()
    local space = Style.space
    local views = {gap = space.xs, wrap = true}
    for _, view in ipairs(Overview.views) do
        views[#views + 1] = ui.button{id = 'view-' .. view.id, text = view.text, onClick = function()
            Shell.showroom:lookFrom(view.id)
        end}
    end

    events.on('configurationChanged', function()
        self:showParts()
    end, {owner = self})

    return ui.scroll{grow = 1,
        ui.column{gap = space.m, padding = space.l,
            ui.column{gap = space.xxs,
                ui.label{text = Product.name, font = 'heading'},
                ui.label{text = Product.description, color = 'textMuted'},
            },
            ui.label{text = 'Make it yours', font = 'caption', color = 'textMuted'},
            ui.list{id = 'parts', items = Overview.partItems(), onSelect = function(event)
                self:openPart(event.item)
            end},
            ui.label{text = 'Look from', font = 'caption', color = 'textMuted'},
            ui.row(views),
            ui.toggle{id = 'notes', text = 'Notes on the chair', checked = true, onChange = function(event)
                Shell.showroom:setNotesShown(event.checked)
            end},
            ui.button{id = 'room', text = 'View in your room', visible = self.roomOffered == true, onClick = function()
                Shell.openRoom()
            end},
            ui.button{id = 'save', text = 'Save as a 3D file', onClick = function()
                Shell.save()
            end},
            ui.row{gap = space.xs, wrap = true,
                ui.button{id = 'reset', text = 'Start over', onClick = function()
                    Shell.confirmReset()
                end},
                ui.button{id = 'reviewOrder', text = 'Review the order', variant = 'primary', onClick = function()
                    Shell.review()
                end},
            },
        },
    }
end

-- A row for each part with the name of its choice and, for a choice of a color, its swatch.
function Overview.partItems()
    local items = {}
    for _, part in ipairs(Product.parts) do
        local choice = Product.chosen(part.id)
        local image = choice.color and Style.swatch(part, choice) or nil
        items[#items + 1] = {id = part.id, text = part.title, caption = choice.name, image = image}
    end
    return items
end

function Overview:showParts()
    self.gui:set('parts', {items = Overview.partItems()})
end

-- Shows or hides the notes on the chair as the toggle does, such as from the automatic run.
function Overview:setNotesShown(shown)
    self.gui:set('notes', {checked = shown})
    Shell.showroom:setNotesShown(shown)
end

-- Shows the way to the room of the person once the device tells that it shows augmented reality.
function Overview:offerRoom(offered)
    self.roomOffered = offered
    if self.gui then
        self.gui:set('room', {visible = offered})
    end
end

function Overview:openPart(partId)
    self.stack:push(require('screens.part')(Product.part(partId)))
end

return Overview
