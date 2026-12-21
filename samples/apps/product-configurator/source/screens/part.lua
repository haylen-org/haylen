-- The choices of one part of the chair, each with its swatch and what it adds to the price. The chair takes a choice as soon as the person picks it, so they compare the choices on the chair, and the back button returns to the options.
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Product = require('product')
local Style = require('style')

local Part = haylen.class('Part', ui.Screen)

function Part:init(part)
    self.part = part
end

function Part:build()
    local space = Style.space
    local items = {}
    for _, choice in ipairs(self.part.choices) do
        local image = choice.color and Style.swatch(self.part, choice) or nil
        items[#items + 1] = {id = choice.id, text = choice.name, caption = Product.priceNote(choice), image = image}
    end

    -- The list follows the choice of the part when it changes from elsewhere, such as when the person starts over.
    events.on('configurationChanged', function()
        self.gui:set('choices', {selected = Product.selection[self.part.id]})
    end, {owner = self})

    return ui.column{gap = 0, grow = 1,
        ui.row{gap = space.xs, padding = {space.s, space.l, 0, space.xs}, alignItems = 'center',
            ui.button{id = 'back', icon = 'icons/back.svg', variant = 'icon', accessibilityLabel = 'Back', onClick = ui.goBack},
            ui.label{text = self.part.title, font = 'heading', grow = 1, wrap = false},
        },
        ui.scroll{grow = 1,
            ui.column{gap = space.m, padding = {space.s, space.l, space.l, space.l},
                ui.list{id = 'choices', items = items, selected = Product.selection[self.part.id], autofocus = true, onSelect = function(event)
                    Product.pick(self.part.id, event.item)
                end},
            },
        },
    }
end

-- Picks a choice as the list does, such as from the automatic run.
function Part:pick(choiceId)
    Product.pick(self.part.id, choiceId)
end

return Part
