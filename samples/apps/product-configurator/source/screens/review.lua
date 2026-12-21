-- The review of the order in a sheet: each part with the choice that the person picked and its price, the total, the time it takes to make, and the button that puts the chair in the cart, which hands "cart" to whoever opened the sheet.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Product = require('product')
local Style = require('style')

local Review = haylen.class('Review', ui.Screen)

function Review:build()
    local space = Style.space
    local lines = {gap = space.s,
        Review.line('The chair', Product.money(Product.basePrice)),
    }
    for _, part in ipairs(Product.parts) do
        local choice = Product.chosen(part.id)
        local price = choice.price == 0 and 'Included' or Product.money(choice.price)
        lines[#lines + 1] = Review.line(part.title .. ', ' .. choice.name, price)
    end

    return ui.column{gap = space.m, padding = space.l,
        ui.label{text = 'Your order', font = 'heading'},
        ui.column(lines),
        ui.divider{},
        Review.line('Total', Product.money(Product.total()), 'heading'),
        ui.label{text = 'Made to order in six weeks, with delivery to your door at no charge.', color = 'textMuted'},
        ui.row{gap = space.xs, wrap = true,
            ui.button{id = 'keepEditing', text = 'Keep editing', onClick = function()
                self.presentation:dismiss()
            end},
            ui.button{id = 'addToCart', text = 'Add to cart', variant = 'primary', autofocus = true, onClick = function()
                self.presentation:dismiss({result = 'cart'})
            end},
        },
    }
end

-- A line of the order: what it is at the start and its price at the end.
function Review.line(text, price, font)
    return ui.row{gap = Style.space.s,
        ui.label{text = text, font = font, grow = 1},
        ui.label{text = price, font = font, wrap = false},
    }
end

return Review
