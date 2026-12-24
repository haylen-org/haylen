-- A language of an app: the invented tongue of an island, which writes its words without spaces and counts one, a pair, a full hand and the rest in forms of their own. The app adds a segmenter that knows the words, so the lines of the paragraph break between them, and the plural rules of the language, so every count picks its form. Without them the engine knows neither, so the whole paragraph is one word, which breaks wherever a line ends, and every count takes one form.
local haylen = require('haylen')
local localization = require('haylen.localization')
local texts = require('haylen.text')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')
local layout = require('categories.interface.layout')

local OwnLanguage = haylen.class('OwnLanguage', Test)

-- A tag of the range that the standard of language tags keeps for private languages.
OwnLanguage.tag = 'qis'

-- The words of the island and what they mean, and the paragraph, which holds nothing but these words.
OwnLanguage.words = {marotika = 'morning', ruheno = 'calm', palokai = 'boat', nevisu = 'sea', lanomi = 'goes', korate = 'far', timuha = 'lantern', senoka = 'home'}
OwnLanguage.sentence = {'marotika', 'ruheno', 'palokai', 'lanomi', 'korate', 'nevisu', 'ruheno', 'timuha', 'palokai', 'lanomi', 'senoka', 'marotika', 'korate', 'nevisu', 'timuha', 'senoka'}

-- The forms of "fish" by the category that the rules pick.
OwnLanguage.forms = {one = '%d sumi', two = '%d sumisumi, a pair', many = '%d sumiruka, full hands', other = '%d sumino'}
OwnLanguage.counts = {1, 2, 3, 5, 7, 10}

OwnLanguage.claim = 'The rules of the app split and count its language'

OwnLanguage.code = [[
text.addLanguageSegmenter({segmentLines = function(self, value, language, found, write)
    local starts = wordStarts(value)        -- The bytes before each known word.
    if not starts then return false end     -- Every other text keeps its breaks.
    for _, offset in ipairs(starts) do write({offset = offset, kind = 'allowed'}) end
    return true
end}, {owner = self})
localization.addPluralRules('qis', {
    select = function(self, count) return count == 1 and 'one' or count == 2 and 'two' or count % 5 == 0 and 'many' or 'other' end,
    selectOrdinal = function(self, count) return 'other' end}, {owner = self})]]

-- Returns where each word after the first starts in a text of the language, as the count of the bytes before it, or `nil` for a text that holds anything but its words.
function OwnLanguage.wordStarts(value)
    local starts, from = {}, 1
    while from <= #value do
        local word
        for candidate in pairs(OwnLanguage.words) do
            if value:sub(from, from + #candidate - 1) == candidate then
                word = candidate
            end
        end
        if not word then
            return nil
        end
        if from > 1 then
            starts[#starts + 1] = from - 1
        end
        from = from + #word
    end
    return starts
end

function OwnLanguage:enter()
    self.width = 300
    self.count = 5
    local meanings = {}
    for _, word in ipairs({'marotika', 'palokai', 'nevisu', 'timuha'}) do
        meanings[#meanings + 1] = ui.badge{text = word .. ', ' .. OwnLanguage.words[word]}
    end
    self:frame({
        hint = 'Change the width of the paragraph and look at the ends of its lines, then turn the rules of the app off: the paragraph becomes one long word, whose lines end in the middle of the words of the island, and every count takes the same form.',
        code = OwnLanguage.code,
        focus = 'rules',
        content = {
            ui.toggle{id = 'rules', text = 'Rules of the app', checked = true, onChange = function(event) self:useRules(event.checked) end},
            layout.columns{
                layout.section('Lines of words without spaces', {grow = 1, align = 'stretch',
                    ui.formField{label = 'Width of the paragraph', ui.slider{id = 'width', min = 160, max = 460, step = 10, value = self.width, showValue = true, decimals = 0, onChange = function(event) self:set('page', {width = event.value}) end}},
                    ui.panel{id = 'page', width = self.width, padding = 16, overflow = 'clip', ui.label{id = 'paragraph', text = table.concat(OwnLanguage.sentence), font = 'heading', wrap = true}},
                    ui.row{gap = 8, wrap = true, children = meanings},
                }),
                layout.section('Forms of a count', {grow = 1, align = 'stretch',
                    ui.formField{label = 'Fish', ui.stepper{id = 'count', value = self.count, min = 1, max = 20, onChange = function(event) self.count = event.value self:showCounts() end}},
                    ui.label{id = 'fish', text = '', font = 'title'},
                    ui.table{id = 'counts', columns = {{text = 'Count', width = 100, align = 'end'}, {text = 'Category', width = 140}, {text = 'Form'}}, rows = {}},
                }),
            },
        },
    })
    self:useRules(true)
    self:check()
end

-- Adds the segmenter and the plural rules, or takes both away, and the texts on the screen lay out again at once.
function OwnLanguage:useRules(on)
    for _, connection in ipairs(self.rules or {}) do
        connection:disconnect()
    end
    self.rules = {}
    if on then
        self.rules = {
            texts.addLanguageSegmenter({segmentLines = function(_, value, _, _, write)
                local starts = OwnLanguage.wordStarts(value)
                if not starts then
                    return false
                end
                for _, offset in ipairs(starts) do
                    write({offset = offset, kind = 'allowed'})
                end
                return true
            end}, {owner = self}),
            localization.addPluralRules(OwnLanguage.tag, {
                select = function(_, count) return count == 1 and 'one' or count == 2 and 'two' or count % 5 == 0 and 'many' or 'other' end,
                selectOrdinal = function() return 'other' end,
            }, {owner = self}),
        }
    end
    self:showCounts()
end

function OwnLanguage.fish(count)
    local category = localization.pluralCategory(count, {language = OwnLanguage.tag})
    return string.format(OwnLanguage.forms[category], count), category
end

function OwnLanguage:showCounts()
    local rows = {}
    for index, count in ipairs(OwnLanguage.counts) do
        local form, category = OwnLanguage.fish(count)
        rows[index] = {id = 'count-' .. count, cells = {count, category:sub(1, 1):upper() .. category:sub(2), form}}
    end
    self:set('counts', {rows = rows})
    self:set('fish', {text = (OwnLanguage.fish(self.count))})
    self:status(#self.rules > 0 and 'The app splits the words and counts by its own rules' or 'The engine knows neither the words nor the counts of the language')
end

-- The breaks of two words fall between them, and another text keeps the breaks of the engine.
function OwnLanguage:check()
    self.results = Results(self.entry.code)
    local breaks, other = texts.lineBreaks('marotikaruheno'), texts.lineBreaks('ab cd')
    local split = breaks[1] and breaks[1].offset == #'marotika'
    local kept = other[1] and other[1].offset == 3
    local _, category = OwnLanguage.fish(10)
    local passed = split and kept and category == 'many'
    self.results:set('rules', passed and 'pass' or 'fail', OwnLanguage.claim, passed and 'A line may start at the second word, an English text keeps its break, and ten fish are full hands.' or string.format('The first break lies at %s, that of the English text at %s, and ten fish are "%s".', breaks[1] and breaks[1].offset, other[1] and other[1].offset, category))
end

return OwnLanguage
