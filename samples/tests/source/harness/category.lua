-- The tests of one category that the filter of the menu shows, each with its code, its title, the mark of its dimension and its description, and a mark on the tests that cannot run on this platform.
local haylen = require('haylen')
local ui = require('haylen.ui')
local window = require('haylen.window')

local catalog = require('harness.catalog')
local categoryContent = require('harness.category-content')
local navigation = require('harness.navigation')

local Category = haylen.class('Category')

Category.buttonWidth = 560

-- The width of the cell that holds the mark of the dimension in the row of a test, which the rows of a list share so their descriptions line up.
Category.badgeWidth = 132

-- Takes the test to focus, the one the player comes back from, or else the test opened last while the list shows it.
function Category:init(category, selected)
    self.category = category
    self.tests = catalog.shownTests(category)
    local last = navigation.lastTest()
    self.selected = selected or (last and last.category == category and catalog.shows(last) and last) or self.tests[1]
end

-- The row of a test in a list: the button with the `id`, the code and the title of the `test`, the mark of its dimension in a cell of its own when `badges` keeps the cell for the list, with the marks of 2D when `mixed` tells that the list mixes dimensions, and the `description` in the `color`.
function Category.testRow(options)
    local test = options.test
    local cells = {ui.button{id = options.id, text = string.format('%s  %s', test.code, test.title), width = Category.buttonWidth, style = catalog.titleStyle, onClick = options.onClick}}
    if options.badges then
        local badge = catalog.badge(test, options.mixed)
        cells[2] = ui.row{width = Category.badgeWidth, children = badge and {ui.badge{text = badge, tone = 'accent'}} or {}}
    end
    cells[#cells + 1] = ui.label{text = options.description, color = options.color, grow = 1}
    return ui.row{gap = 24, children = cells}
end

-- Whether any test of a list carries the mark of its dimension, so the rows of the list keep a cell for it.
function Category.hasBadges(tests, mixed)
    for _, test in ipairs(tests) do
        if catalog.badge(test, mixed) then
            return true
        end
    end
    return false
end

function Category:enter()
    window.setBackLeavesApp(false)
    local rows = {}
    if #self.tests == 0 then
        rows[1] = ui.emptyState{title = 'No tests yet', message = 'The manifest of this category lists no tests.'}
    end
    local mixed = catalog.mixes(self.tests)
    local badges = Category.hasBadges(self.tests, mixed)
    for _, test in ipairs(self.tests) do
        local description = test.description
        local reason = catalog.unsupported(test)
        if reason then
            description = string.format('Unsupported on "%s". %s', haylen.platform, description)
        end
        rows[#rows + 1] = Category.testRow{id = test.code, test = test, badges = badges, mixed = mixed, description = description, color = reason and 'warningText' or 'textMuted', onClick = function()
            self.selected = test
            navigation.openTest(test)
        end}
    end

    self.gui = ui.mount(ui.column{
        padding = {32, 48},
        gap = 24,
        onCancel = navigation.back,
        ui.row{gap = 24, align = 'start',
            ui.button{id = 'back', text = 'Back', onClick = navigation.back},
            ui.pageHeader{title = string.format('%s  %s', self.category.prefix, self.category.title), caption = self.category.description, grow = 1},
        },
        ui.scroll{grow = 1, ui.column{gap = 12, padding = {0, 24, 0, 0}, children = rows}},
    }, {owner = self})
    self.gui:command(self.selected and self.selected.code or 'back', 'focus')

    -- The content comes down while the person reads the list, and a test that opens before it arrived shows the rest of the download.
    if not categoryContent.isLocal(self.category) then
        categoryContent.prefetch(self.category)
    end
end

-- Coming back from a test keeps the focus on the test that was open, which the UI gives back to the list.
function Category:uncovered()
    window.setBackLeavesApp(false)
end

return Category
