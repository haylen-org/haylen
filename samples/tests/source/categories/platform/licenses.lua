-- The licenses of everything that the app ships, which `system.licensesAsync` reads from the notices of the product: the engine and its libraries first and the plugins after them, with the whole text of the one picked, or the reason in place of the list where the notices cannot be read.
local haylen = require('haylen')
local system = require('haylen.system')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Licenses = haylen.class('Licenses', Test)

Licenses.code = [[
local licenses, message, failure = system.licensesAsync({owner = self}):await()
if failure then
    print(failure.code, message)
    return
end
print(licenses[1].name, licenses[1].license, licenses[1].text)]]

function Licenses:enter()
    self:frame{
        hint = 'Pick a license to read its text, and scroll the text with the wheel, a finger or its bar.',
        code = Licenses.code,
        fixed = true,
        content = {
            ui.row{id = 'found', grow = 1, gap = 24, align = 'stretch', visible = false,
                ui.panel{width = 560, align = 'stretch', gap = 12,
                    ui.sectionTitle{id = 'count', text = 'What the app ships'},
                    ui.scroll{grow = 1, height = 0, ui.list{id = 'licenses', items = {}, onSelect = function(event) self:pick(event.item) end}},
                },
                ui.panel{grow = 1, align = 'stretch', gap = 12,
                    ui.sectionTitle{id = 'name', text = ''},
                    ui.scroll{id = 'page', grow = 1, height = 0, scrollbar = true, ui.label{id = 'text', text = '', align = 'stretch'}},
                },
            },
            ui.column{id = 'refused', grow = 1, gap = 16, justify = 'center', align = 'stretch',
                ui.label{id = 'reason', text = 'Reading the licenses of the app.', color = 'textMuted', textAlign = 'center', align = 'center', maxWidth = 900},
            },
        },
    }
    haylen.spawn(function() self:read() end, {owner = self})
    self:expect{failure = 'The app told no license of what it ships.', seconds = 10, check = function()
        return self.licenses ~= nil and next(self.licenses) ~= nil, self.problem
    end}
end

function Licenses:read()
    local licenses, message, failure = system.licensesAsync({owner = self}):await()
    if failure then
        self:log('The licenses failed with "%s". %s', failure.code, message)
        self.problem = message
        self:set('reason', {text = message})
        return
    end

    local items = {}
    self.licenses = {}
    for index, entry in ipairs(licenses) do
        local id = 'license-' .. index
        items[index] = {id = id, text = entry.name, caption = entry.license}
        self.licenses[id] = entry
    end
    self:log('The app ships %d licenses.', #licenses)
    self:set('count', {text = string.format('What the app ships, %d licenses', #licenses)})
    self:set('licenses', {items = items, selected = items[1].id})
    self:set('refused', {visible = false})
    self:set('found', {visible = true})
    self:pick(items[1].id)
end

function Licenses:pick(id)
    local entry = self.licenses[id]
    self:set('name', {text = entry.name .. ', ' .. entry.license})
    self:set('text', {text = entry.text})
    self.gui:command('page', 'scrollTo', {offset = 0, animated = false})
end

return Licenses
