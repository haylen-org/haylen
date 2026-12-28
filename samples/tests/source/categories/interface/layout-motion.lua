-- A list whose items fade in as they come, fade out as they leave and slide to their new places as the list adds, removes and shuffles them, with one layout for each change, and a grid of photos that opens a photo in a stack through a shared element that flies from its cell to its place in the detail and back.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local LayoutMotion = haylen.class('LayoutMotion', Test)

LayoutMotion.code = [[
ui.column{id = 'list', animateLayout = {spring = 'motion.snappy'}}
item = {transition = 'motion.medium',
    appear = {opacity = 0, transform = {translateX = -24}},
    disappear = {opacity = 0, transform = {scale = 0.9}}}
gui:replaceChildren('list', items)  -- Siblings slide, layout runs once.
ui.button{transitionId = 'photo-3', onClick = open}  -- Flies into the detail.]]

LayoutMotion.fruits = {'Apples', 'Bread', 'Cheese', 'Dates', 'Eggs', 'Figs', 'Grapes', 'Honey'}
LayoutMotion.photos = {'#FF2E7D32', '#FF1565C0', '#FFEF6C00', '#FF6A1B9A', '#FFC62828', '#FF00838F'}
LayoutMotion.icons = {'gem', 'coin', 'potion', 'shield', 'sword', 'star'}

LayoutMotion.itemStyle = {
    transition = 'motion.medium',
    appear = {opacity = 0, transform = {translateX = -24}},
    disappear = {opacity = 0, transform = {scale = 0.9}},
}

-- The detail of a photo, a card of one color that the photo of the grid grows into.
local Photo = haylen.class('Photo', ui.Screen)

function Photo:init(index)
    self.index = index
end

function Photo:build()
    return ui.column{gap = 16, padding = 16,
        ui.card{transitionId = 'photo-' .. self.index, height = 260, align = 'stretch', alignItems = 'center', justify = 'center', style = {background = LayoutMotion.photos[self.index], radius = 20},
            ui.icon{image = layout.icon(LayoutMotion.icons[self.index]), size = 120},
        },
        ui.label{text = string.format('Photo %d', self.index), font = 'title'},
        ui.button{id = 'close', text = 'Back to the grid', autofocus = true, onClick = function() self.stack:pop() end},
    }
end

-- The photos, square buttons of one color that fill the cells of the grid and open their detail in the stack.
local Grid = haylen.class('Grid', ui.Screen)

function Grid:build()
    local cells = {}
    for index, color in ipairs(LayoutMotion.photos) do
        cells[index] = ui.button{id = 'photo-' .. index, transitionId = 'photo-' .. index, icon = layout.icon(LayoutMotion.icons[index]), iconPlacement = 'top', aspectRatio = 1, accessibilityLabel = string.format('Photo %d', index), style = {background = color, radius = 12}, onClick = function()
            self.stack:push(Photo(index))
        end}
    end
    return ui.grid{minColumnWidth = 160, columns = 6, gap = 12, padding = 16, alignItems = 'stretch', children = cells}
end

function LayoutMotion:init(entry)
    LayoutMotion.super.init(self, entry)
    self.items = {1, 2, 3, 4}
    self.next = 5
end

function LayoutMotion:enter()
    self:frame{
        hint = 'Add, remove and shuffle the items to see them come, leave and slide. Tap a photo to open it, and go back to fly it into its cell.',
        code = LayoutMotion.code,
        focus = 'add',
        content = {self:columns()},
    }
    self.gui.sharedFocus = true
    ui.newNavigationStack{gui = self.gui, id = 'photos', root = Grid(), owner = self}
    self:report('The list holds four items.')
end

function LayoutMotion:report(text)
    self:set('status', {text = text})
end

function LayoutMotion:columns()
    return layout.columns{
        layout.section('A list that moves', {width = 500, gap = 12,
            ui.row{gap = 8, wrap = true, lineGap = 8,
                ui.button{id = 'add', text = 'Add', variant = 'primary', onClick = function() self:add() end},
                ui.button{id = 'remove', text = 'Remove', onClick = function() self:remove() end},
                ui.button{id = 'shuffle', text = 'Shuffle', onClick = function() self:shuffle() end},
            },
            ui.column{id = 'list', gap = 8, align = 'stretch', animateLayout = {spring = 'motion.snappy'}, children = self:rows()},
        }),
        layout.section('A shared element', {grow = 1, gap = 12, align = 'stretch',
            ui.column{id = 'photos', height = layout.grown(420), align = 'stretch', overflow = 'clip'},
        }),
    }
end

-- The rows of the items, each keyed by its id, so a row that moves is the same row after the list changes.
function LayoutMotion:rows()
    local rows = {}
    for index, item in ipairs(self.items) do
        local name = LayoutMotion.fruits[(item - 1) % #LayoutMotion.fruits + 1]
        rows[index] = ui.card{id = 'item-' .. item, padding = {10, 16}, align = 'stretch', style = LayoutMotion.itemStyle,
            ui.label{text = string.format('%s %d', name, item)},
        }
    end
    return rows
end

function LayoutMotion:refresh(text)
    self.gui:replaceChildren('list', self:rows())
    self:report(text)
end

function LayoutMotion:add()
    table.insert(self.items, math.random(1, #self.items + 1), self.next)
    self.next = self.next + 1
    self:refresh(string.format('An item came, and the list holds %d items.', #self.items))
end

function LayoutMotion:remove()
    if #self.items == 0 then
        self:report('The list is empty. Add an item first.')
        return
    end
    table.remove(self.items, math.random(1, #self.items))
    self:refresh(string.format('An item left, and the list holds %d items.', #self.items))
end

function LayoutMotion:shuffle()
    for index = #self.items, 2, -1 do
        local other = math.random(1, index)
        self.items[index], self.items[other] = self.items[other], self.items[index]
    end
    self:refresh('The items slide to their new places.')
end

return LayoutMotion
