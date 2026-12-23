-- The label of a piece on a board beside it: its name and its words, the finishes that the person picks from and the switch of its motion, which follow the piece wherever it changes.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Board = require('board')
local Collection = require('collection')

local Label = haylen.class('Label', Board)

-- The size of the label in units of the UI.
Label.size = {width = 400, height = 348}

function Label:init(world, piece, owner)
    Label.super.init(self, world, Label.size.width, Label.size.height, owner)
    self.piece = piece
    local items = {}
    for _, finish in ipairs(piece.finishes) do
        items[#items + 1] = {id = finish.id, text = finish.name}
    end
    self:mount({
        ui.label{text = piece.name, font = 'title', wrap = false},
        ui.label{text = piece.words, color = 'textMuted', grow = 1},
        ui.segmentedControl{id = 'finish', items = items, selected = Collection.finish(piece).id, accessibilityLabel = 'Finish', onChange = function(event) Collection.pick(piece, event.value) end},
        ui.toggle{id = 'moving', text = 'Moves', checked = Collection.isMoving(piece), onChange = function(event) Collection.setMoving(piece, event.checked) end},
    })
end

function Label:refresh()
    self.gui:set('finish', {selected = Collection.finish(self.piece).id})
    self.gui:set('moving', {checked = Collection.isMoving(self.piece)})
end

return Label
