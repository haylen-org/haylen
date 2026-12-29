-- Save versions: a slot written by version 1 of a game read by version 3 through two migrations, the version and backup of every write, the export of a slot and its import on another device that saved the slot too, and the event of every write.
local events = require('haylen.events')
local haylen = require('haylen')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Test = require('harness.test')
local Activity = require('categories.files.activity')

local SaveVersions = haylen.class('SaveVersions', Test)

-- The test damages its slots and makes copies that conflict on purpose, which the log tells.
SaveVersions.writesLog = true

SaveVersions.code = [[
storage.setSaveVersion(3)
storage.addMigration(1, function(data) data.inventory, data.items = data.items, nil return data end)
storage.addMigration(2, function(data) data.stamina = 100 return data end)
local data = storage.readSlot('versions')  -- A version 1 slot comes back as version 3.
local imported = storage.importSlot('versions', storage.exportSlot('versions'), {policy = 'replace'})]]

local kSlot = 'versions'
local kCopy = 'versions-copy'

function SaveVersions:enter()
    self.history = Activity(self, 'history', 'Write the slot as version 1 to begin.')
    events.on('saveSlotWritten', function(info)
        self:note(string.format('Event "saveSlotWritten" for "%s", version %d.', info.slot, info.version))
    end, {owner = self})
    self:frame{
        code = SaveVersions.code,
        hint = 'Write a slot as version 1, then read it as version 3, damage it, and move it to another device.',
        content = {ui.row{wrap = true, grow = 1, gap = 24, alignItems = 'stretch',
            ui.panel{width = 520, gap = 12,
                ui.sectionTitle{text = 'Versions of the game'},
                ui.button{id = 'old', text = 'Write as version 1', align = 'stretch', onClick = function() self:writeOld() end},
                ui.button{id = 'upgrade', text = 'Read as version 3', align = 'stretch', onClick = function() self:readUpgraded() end},
                ui.button{id = 'write', text = 'Write again as version 3', align = 'stretch', onClick = function() self:writeNew() end},
                ui.button{id = 'damage', text = 'Damage the file and read it', align = 'stretch', onClick = function() self:damage() end},
                ui.button{id = 'export', text = 'Import on another device', align = 'stretch', onClick = function() self:transfer() end},
            },
            ui.panel{width = 520, grow = 1, gap = 12,
                ui.sectionTitle{text = 'The slot "versions"'},
                ui.label{id = 'state', text = 'The slot is empty.', font = 'heading', color = 'textMuted'},
                ui.sectionTitle{text = 'History'},
                self.history:node(),
            },
        }},
    }
end

function SaveVersions:exit()
    SaveVersions.super.exit(self)
    storage.setSaveVersion(1)
    storage.removeSlot(kSlot)
    storage.removeSlot(kCopy)
end

-- Adds a line to the history and shows the slot as it is now.
function SaveVersions:note(line)
    self.history:add(line)
    local ok, state = pcall(self.describe, self, kSlot)
    if not ok then
        self:set('state', {text = 'The slot is damaged.', color = 'dangerText'})
    elseif state == 'empty' then
        self:set('state', {text = 'The slot is empty.', color = 'textMuted'})
    else
        self:set('state', {text = (state:gsub('^%l', string.upper)), color = 'text'})
    end
end

function SaveVersions:describe(slot)
    local info = storage.slotInfo(slot)
    return info and string.format('version %d, id %s%s', info.version, info.id:sub(1, 6), info.recovered and ', recovered from the backup' or '') or 'empty'
end

function SaveVersions:writeOld()
    storage.removeSlot(kSlot)  -- Version 1 never writes over a slot of version 3.
    storage.setSaveVersion(1)
    storage.writeSlot(kSlot, {items = {'axe', 'rope'}, hp = 3}, {summary = {title = 'Version 1'}})
    self:note('Wrote the slot as ' .. self:describe(kSlot) .. '.')
end

-- Version 2 renamed the items, and version 3 added stamina.
function SaveVersions:readUpgraded()
    storage.setSaveVersion(3)
    storage.addMigration(1, function(data)
        data.inventory, data.items = data.items, nil
        return data
    end, {owner = self})
    storage.addMigration(2, function(data)
        data.stamina = 100
        return data
    end, {owner = self})
    local ok, data = pcall(storage.readSlot, kSlot)
    if not ok or not data then
        self:note(ok and 'The slot is empty, so write it first.' or 'Reading raised: ' .. data)
        return
    end
    self:note(string.format('Read %s as version 3: inventory "%s", stamina %d.', self:describe(kSlot), table.concat(data.inventory or {}, '", "'), data.stamina or 0))
end

function SaveVersions:writeNew()
    storage.setSaveVersion(3)
    storage.writeSlot(kSlot, {inventory = {'axe'}, stamina = 80, hp = 3}, {summary = {title = 'Version 3'}})
    self:note('Wrote the slot as ' .. self:describe(kSlot) .. '.')
end

function SaveVersions:damage()
    if not storage.slotExists(kSlot) then
        self:note('The slot is empty, so write it first.')
        return
    end
    storage.writeText('saves/' .. kSlot .. '.json', '{"data": ')
    local ok, result = pcall(storage.slotInfo, kSlot)
    self:note(ok and 'After the damage the slot reads as ' .. self:describe(kSlot) .. '.' or 'After the damage reading raised: ' .. result)
end

function SaveVersions:transfer()
    local bytes = storage.exportSlot(kSlot)
    if not bytes then
        self:note('The slot is empty, so write it first.')
        return
    end
    storage.removeSlot(kCopy)
    storage.writeSlot(kCopy, {inventory = {}, stamina = 1}, {summary = {title = 'Other device'}})
    local state = storage.importSlot(kCopy, bytes)
    self:note(string.format('Exported %d bytes. The other device saved the slot too, so it answered "%s" and holds %s.', #bytes, state, self:describe(kCopy)))
    state = storage.importSlot(kCopy, bytes, {policy = 'replace'})
    self:note(string.format('With the policy "replace" it answered "%s" and holds %s.', state, self:describe(kCopy)))
end

return SaveVersions
