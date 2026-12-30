-- The function `storage.writeSlot` keeps the data of a game with a summary and the time, `storage.slotInfo` and `storage.listSlots` feed a load menu, and `storage.readSlot` and `storage.removeSlot` load and delete. The game also saves itself to `autosave` when the test closes, and the first visit saves two example games so the load menu has something to show.
local haylen = require('haylen')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Test = require('harness.test')

local SaveSlots = haylen.class('SaveSlots', Test)

-- The test damages its slots on purpose, which the log tells.
SaveSlots.writesLog = true

SaveSlots.code = [[
storage.writeSlot('slot-1', game, {summary = {day = 4, wood = 12, place = 'Beach'}})
for _, info in ipairs(storage.listSlots()) do print(info.slot, info.damaged or info.summary.day) end  -- Newest first.
local loaded = storage.readSlot('slot-1')
storage.removeSlot('slot-1')]]

SaveSlots.slots = {'slot-1', 'slot-2', 'slot-3', 'autosave'}
SaveSlots.names = {['slot-1'] = 'Slot 1', ['slot-2'] = 'Slot 2', ['slot-3'] = 'Slot 3', autosave = 'Autosave'}
-- The games that the first visit saves in the first two slots.
SaveSlots.examples = {{slot = 'slot-1', game = {day = 4, wood = 12, place = 2, inventory = {'axe', 'rope'}}}, {slot = 'slot-2', game = {day = 9, wood = 30, place = 4, inventory = {'axe', 'lantern'}}}}
SaveSlots.places = {'Beach', 'Forest', 'Cave', 'Lighthouse'}

function SaveSlots:init(entry)
    SaveSlots.super.init(self, entry)
    local ok, saved = pcall(storage.readSlot, 'autosave')
    self.game = ok and saved or {day = 1, wood = 0, place = 1, inventory = {'axe'}}
    self.selected = SaveSlots.slots[1]
end

function SaveSlots:enter()
    self:frame{
        code = SaveSlots.code,
        hint = 'Change the game, pick a slot in the table and save, load or delete it. Damage a slot saved twice to see its backup take its place, and one saved once to see how a broken file is reported.',
        focus = 'day',
        content = {ui.row{wrap = true, grow = 1, gap = 24,
            ui.panel{width = 460, align = 'stretch', gap = 12,
                ui.sectionTitle{text = 'The game'},
                ui.label{id = 'game', text = ''},
                ui.button{id = 'day', text = 'Sleep until tomorrow', align = 'stretch', onClick = function()
                    self.game.day = self.game.day + 1
                    self:showGame()
                end},
                ui.button{id = 'wood', text = 'Chop wood', align = 'stretch', onClick = function()
                    self.game.wood = self.game.wood + 3
                    self:showGame()
                end},
                ui.button{id = 'travel', text = 'Travel', align = 'stretch', onClick = function()
                    self.game.place = self.game.place % #SaveSlots.places + 1
                    self:showGame()
                end},
            },
            ui.panel{grow = 1, align = 'stretch', gap = 12,
                ui.sectionTitle{text = 'Slots'},
                ui.table{id = 'slots', columns = {{text = 'Slot', width = 180}, {text = 'Place'}, {text = 'Day', width = 130, align = 'end'}, {text = 'Wood', width = 130, align = 'end'}, {text = 'Saved', width = 280, align = 'end'}}, rows = {}, selected = self.selected, onSelect = function(event)
                    self.selected = event.item
                    self:refresh()
                end},
                ui.label{id = 'newest', text = '', color = 'textMuted'},
                ui.alert{id = 'problem', tone = 'danger', title = 'The slot could not be read', message = '', visible = false},
                ui.row{wrap = true, gap = 12,
                    ui.button{id = 'save', text = 'Save', variant = 'primary', onClick = function()
                        self:save()
                    end},
                    ui.button{id = 'load', text = 'Load', onClick = function()
                        self:loadSlot()
                    end},
                    ui.button{id = 'delete', text = 'Delete', variant = 'destructive', onClick = function()
                        self:confirmDelete()
                    end},
                    ui.button{id = 'damage', text = 'Damage the file', onClick = function()
                        storage.writeText('saves/' .. self.selected .. '.json', '{"data": ')
                        self:refresh()
                    end},
                },
            },
        }},
    }
    self:saveExamples()
    self:showGame()
    self:refresh()
    self:expect{failure = 'The storage lists no slot, though the test saved two games.', seconds = 0, check = function()
        return #storage.listSlots() > 0
    end}
end

-- The first visit, with no slot saved yet, saves the example games.
function SaveSlots:saveExamples()
    if #storage.listSlots() > 0 then
        return
    end
    for _, example in ipairs(SaveSlots.examples) do
        local game = example.game
        storage.writeSlot(example.slot, game, {summary = {day = game.day, wood = game.wood, place = SaveSlots.places[game.place]}})
    end
end

-- Leaving the test saves the game to `autosave`, which the test reads back the next time it opens.
function SaveSlots:exit()
    storage.writeSlot('autosave', self.game, {summary = self:summary()})
    SaveSlots.super.exit(self)
end

function SaveSlots:report(text)
    self:set('status', {text = text})
end

-- The time of a save as the clock of today, or the date of an older day.
function SaveSlots.when(seconds)
    if os.date('%Y-%m-%d', seconds) == os.date('%Y-%m-%d') then
        return 'Today ' .. os.date('%H:%M', seconds)
    end
    return os.date('%Y-%m-%d', seconds)
end

function SaveSlots:summary()
    return {day = self.game.day, wood = self.game.wood, place = SaveSlots.places[self.game.place]}
end

function SaveSlots:showGame()
    local game = self.game
    self:set('game', {text = string.format('Day %d at the %s\nWood %d, carrying %s', game.day, SaveSlots.places[game.place], game.wood, table.concat(game.inventory, ', '))})
end

-- Fills the table from `storage.slotInfo`, which raises for a damaged file, so every slot is read on its own and a broken one shows its error.
function SaveSlots:refresh()
    local rows = {}
    local problem
    for index, slot in ipairs(SaveSlots.slots) do
        local ok, info = pcall(storage.slotInfo, slot)
        if not ok then
            rows[index] = {id = slot, cells = {SaveSlots.names[slot], 'Damaged', '', '', ''}}
            problem = slot == self.selected and info or problem
        elseif info then
            local place = info.recovered and info.summary.place .. ', from the backup' or info.summary.place
            rows[index] = {id = slot, cells = {SaveSlots.names[slot], place, info.summary.day, info.summary.wood, SaveSlots.when(info.savedAt)}}
        else
            rows[index] = {id = slot, cells = {SaveSlots.names[slot], 'Empty', '', '', ''}}
        end
    end
    self:set('slots', {rows = rows, selected = self.selected})
    self:set('problem', {visible = problem ~= nil, message = problem or ''})

    local slots = storage.listSlots()
    local names = {}
    for index, info in ipairs(slots) do
        names[index] = info.damaged and '"' .. info.slot .. '" (damaged)' or '"' .. info.slot .. '"'
    end
    local listed = #names > 0 and ', newest first: ' .. table.concat(names, ', ') .. '.' or '.'
    self:set('newest', {text = string.format('The call "storage.listSlots()" returns %d slots%s', #slots, listed)})
end

function SaveSlots:save()
    storage.writeSlot(self.selected, self.game, {summary = self:summary()})
    self:report(string.format('Called "storage.writeSlot(\'%s\', game, {summary = summary})".', self.selected))
    self:refresh()
end

function SaveSlots:loadSlot()
    local ok, game = pcall(storage.readSlot, self.selected)
    if not ok then
        self:report('The call "storage.readSlot" raised: ' .. game)
        return
    end
    if not game then
        self:report('The call "storage.readSlot" returned "nil", so the slot is empty.')
        return
    end
    self.game = game
    self:showGame()
    self:report(string.format('The call "storage.readSlot(\'%s\')" loaded the game.', self.selected))
end

function SaveSlots:delete()
    self:report(string.format('The call "storage.removeSlot(\'%s\')" returned "%s".', self.selected, tostring(storage.removeSlot(self.selected))))
    self:refresh()
end


-- Asks before the selected slot goes away.
function SaveSlots:confirmDelete()
    ui.presentAlert{title = 'Delete the slot?', message = 'The slot "' .. self.selected .. '" will be gone for good.', owner = self,
        actions = {{id = 'keep', text = 'Keep it', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}},
        onDismiss = function(event)
            if event.result == 'delete' then
                self:delete()
            end
        end}
end
return SaveSlots
