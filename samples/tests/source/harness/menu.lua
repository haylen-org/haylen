-- The root screen: the filter of the tests by their dimension, the categories by section, a search by code or title over every test of the filter, the last test opened and the automatic run of every test.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local catalog = require('harness.catalog')
local Category = require('harness.category')
local navigation = require('harness.navigation')

local Menu = haylen.class('Menu', scene.Scene)

Menu.columns = 4
Menu.filterWidth = 480

-- Takes the category to focus, the one the player comes back from.
function Menu:init(selected)
    local last = navigation.lastTest()
    self.selected = selected or (last and last.category) or catalog.categories[1]
    self.query = ''
end

function Menu:enter()
    window.setBackLeavesApp(true)
    self.gui = ui.mount(ui.column{
        padding = {32, 48},
        gap = 24,
        ui.pageHeader{id = 'header', title = haylen.config.name, caption = Menu.caption()},
        ui.segmentedControl{id = 'filter', width = Menu.filterWidth, items = catalog.filters, selected = catalog.filter, onChange = function(event)
            self:filter(event.value)
        end},
        ui.row{id = 'actions', gap = 16, children = self:actions()},
        ui.scroll{grow = 1, ui.column{id = 'body', gap = 16, padding = {0, 24, 0, 0}, children = self:sections()}},
    }, {owner = self})
    self.gui:command(self:focusTarget(), 'focus')
end

-- Coming back from a category offers the test opened last.
function Menu:resume()
    window.setBackLeavesApp(true)
    self:showContinue()
end

-- The tests and categories that the filter of the menu shows, and how to pick one.
function Menu.caption()
    local tests, categories = 0, 0
    for _, category in ipairs(catalog.categories) do
        local shown = #catalog.shownTests(category)
        tests = tests + shown
        if shown > 0 then
            categories = categories + 1
        end
    end
    return string.format('%d tests in %d categories on "%s". Pick a category, or search a test by its code or its title.', tests, categories, haylen.platform)
end

-- The category that the menu focuses as it opens: the one the player comes back from while the filter shows it, or else the filter.
function Menu:focusTarget()
    if #catalog.shownTests(self.selected) > 0 then
        return self.selected.folder
    end
    return 'filter'
end

-- Shows the categories and the tests of another filter, which lasts while the project runs, with the search of the field applied to them.
function Menu:filter(filter)
    catalog.setFilter(filter)
    self.gui:set('header', {caption = Menu.caption()})
    self:showContinue()
    self:search(self.query)
end

function Menu:showContinue()
    self.gui:set('continue', Menu.continueProperties(navigation.lastTest()))
end

-- The text of the button that opens the test opened last, which shows while the filter shows that test.
function Menu.continueProperties(last)
    if last == nil or not catalog.shows(last) then
        return {text = '', visible = false}
    end
    return {text = string.format('Continue with %s', last.code), visible = true}
end

-- The search, the way back to the test opened last, the automatic run of every test and a Quit button where quitting closes the app.
function Menu:actions()
    local continue = Menu.continueProperties(navigation.lastTest())
    continue.id = 'continue'
    continue.onClick = function()
        navigation.openTest(navigation.lastTest())
    end
    local nodes = {
        ui.filterField{id = 'search', placeholder = 'Search by code or title, such as "PHY-004" or "ragdoll"', grow = 1, onChange = function(event)
            self:search(event.value)
        end, onSubmit = function(event)
            local found = catalog.search(event.value)[1]
            if found then
                navigation.openTest(found)
            end
        end},
        ui.button(continue),
        ui.button{id = 'runAll', text = 'Run all', onClick = function()
            require('harness.runner').start()
        end},
    }
    if haylen.canQuit() then
        nodes[#nodes + 1] = ui.button{id = 'quit', text = 'Quit', onClick = function() haylen.quit() end}
    end
    return nodes
end

-- The categories under the title of each section, each with its prefix and its number of tests, without the categories and sections that hold no test of the filter of a dimension.
function Menu:sections()
    local nodes = {}
    for _, section in ipairs(catalog.sections) do
        local cells = {}
        for _, category in ipairs(section.categories) do
            local count = #catalog.shownTests(category)
            if count > 0 or catalog.filter == 'all' then
                cells[#cells + 1] = ui.column{gap = 4,
                    ui.button{id = category.folder, text = category.title, align = 'stretch', onClick = function()
                        self.selected = category
                        navigation.openCategory(category)
                    end},
                    ui.label{text = string.format('%s, %d %s', category.prefix, count, count == 1 and 'test' or 'tests'), font = 'caption', color = 'textMuted'},
                }
            end
        end
        if #cells > 0 then
            nodes[#nodes + 1] = ui.sectionTitle{text = section.title}
            nodes[#nodes + 1] = ui.grid{columns = Menu.columns, gap = 16, children = cells}
        end
    end
    return nodes
end

-- Shows the tests of the filter that match the query in place of the categories, or the categories again once the query is empty.
function Menu:search(query)
    self.query = query
    if query:match('^%s*$') then
        self.gui:replaceChildren('body', self:sections())
        return
    end
    local found = catalog.search(query)
    local mixed = catalog.mixes(found)
    local badges = Category.hasBadges(found, mixed)
    local rows = {}
    for _, test in ipairs(found) do
        rows[#rows + 1] = Category.testRow{id = 'found-' .. test.code, test = test, badges = badges, mixed = mixed, description = test.description, color = 'textMuted', onClick = function()
            navigation.openTest(test)
        end}
    end
    if #rows == 0 then
        rows[1] = ui.emptyState{title = 'No test matches', message = string.format('No code or title of the tests of the filter contains "%s".', query)}
    end
    self.gui:replaceChildren('body', rows)
end

return Menu
