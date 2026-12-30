-- Two devices of one player, a phone and a tablet, share the slot "journey" through the save backend "native-demo.Saves" of the engine part of "native-demo", which keeps its slots in memory. The page opens after both played while they were offline: the phone pushed first, so the push of the tablet answered "conflict", changed nothing and waits for the choice of the player. The app has one storage, so the page keeps the bytes of the slot of each device with `storage.exportSlot` and puts them back with `storage.importSlot` before the device calls the backend.
local haylen = require('haylen')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Test = require('harness.test')

local TwoDevices = haylen.class('TwoDevices', Test)

-- The test makes copies that conflict on purpose, which the log tells.
TwoDevices.writesLog = true

TwoDevices.code = [[
local answer = storage.pushSlotAsync('native-demo.Saves', 'journey', {owner = self}):await()
if answer.state == 'conflict' then  -- Both devices played, so the player chooses: 'keep', 'replace' or merged data.
    answer = storage.resolveSlotAsync('native-demo.Saves', 'journey', answer, 'keep', {owner = self}):await()
end
-- The other device takes the choice with its next pull and asks nothing.
storage.pullSlotAsync('native-demo.Saves', 'journey', {owner = self}):await()]]

TwoDevices.backend = 'native-demo.Saves'
TwoDevices.slot = 'journey'
TwoDevices.firstGame = {day = 1, wood = 2, fish = 2}
-- How many of the latest steps the page lists, which keeps the three panels in view.
TwoDevices.listed = 6
TwoDevices.tones = {stored = 'success', replaced = 'success', unchanged = 'neutral', behind = 'information', conflict = 'warning'}

-- What each state means for the player, which the panel of the device says under it.
TwoDevices.meanings = {
    stored = 'The cloud took the save of this device.',
    replaced = 'This device took the save of the cloud.',
    unchanged = 'This device already holds the newest save.',
    behind = 'The cloud is ahead of this device, so pull.',
    conflict = 'Both devices played. Nothing changed, and the player chooses.',
}

function TwoDevices:init(entry)
    TwoDevices.super.init(self, entry)
    self.phone = {id = 'phone', name = 'Phone', finds = 'wood', action = 'Chop wood for a day'}
    self.tablet = {id = 'tablet', name = 'Tablet', finds = 'fish', action = 'Fish for a day'}
end

function TwoDevices:enter()
    self:frame{
        code = TwoDevices.code,
        hint = 'Choose which save stays on the tablet, then pull on the phone. Play on both devices again before you push to see the next conflict.',
        focus = 'tablet-push',
        content = {ui.row{wrap = true, grow = 1, gap = 24, alignItems = 'stretch',
            self:devicePanel(self.phone),
            ui.panel{width = 420, grow = 1, gap = 12,
                ui.sectionTitle{text = 'Cloud'},
                ui.label{id = 'cloud-game', text = 'Empty', font = 'heading'},
                ui.label{id = 'cloud-id', text = '', font = 'caption', color = 'textMuted'},
                ui.button{id = 'again', text = 'Start over', align = 'stretch', onClick = function() self:run(self.tell) end},
                ui.sectionTitle{text = 'Latest steps, newest first'},
                ui.label{id = 'steps', text = '', color = 'textMuted'},
            },
            self:devicePanel(self.tablet),
        }},
    }
    self:run(self.tell)
    self:expect{failure = 'The tablet did not hear that both devices played.', seconds = 10, check = function()
        return self.tablet.conflict ~= nil
    end}
end

function TwoDevices:exit()
    TwoDevices.super.exit(self)
    storage.removeSlot(TwoDevices.slot)
end

-- The panel of a device: what it holds, the state that its last call answered, its buttons and, while a conflict waits, the question to the player.
function TwoDevices:devicePanel(device)
    local id = device.id
    return ui.panel{width = 460, grow = 1, gap = 12,
        ui.sectionTitle{text = device.name},
        ui.label{id = id .. '-game', text = 'Empty', font = 'heading'},
        ui.label{id = id .. '-id', text = '', font = 'caption', color = 'textMuted'},
        ui.row{gap = 12, minHeight = ui.themeMetric('controlHeight'),
            ui.badge{id = id .. '-state', text = 'No call yet'},
            ui.label{id = id .. '-meaning', text = '', color = 'textMuted', grow = 1},
        },
        ui.button{id = id .. '-play', text = device.action, align = 'stretch', onClick = function() self:run(self.play, device) end},
        ui.row{gap = 12,
            ui.button{id = id .. '-push', text = 'Push', grow = 1, onClick = function() self:run(self.push, device) end},
            ui.button{id = id .. '-pull', text = 'Pull', grow = 1, onClick = function() self:run(self.pull, device) end},
        },
        ui.column{id = id .. '-question', gap = 12, align = 'stretch', visible = false,
            ui.label{text = 'Which save stays?', color = 'warningText'},
            ui.row{gap = 12, wrap = true,
                ui.button{id = id .. '-keep', text = device.name, variant = 'primary', grow = 1, onClick = function() self:run(self.resolve, device, 'keep') end},
                ui.button{id = id .. '-replace', text = 'Cloud', grow = 1, onClick = function() self:run(self.resolve, device, 'replace') end},
                ui.button{id = id .. '-merge', text = 'Merge both', grow = 1, onClick = function() self:run(self.merge, device) end},
            },
        },
    }
end

-- Runs one step at a time, since both devices take turns in the one storage of the app, so a press while a step runs does nothing.
function TwoDevices:run(step, ...)
    if self.busy then
        return
    end
    self.busy = true
    local arguments = table.pack(...)
    haylen.spawn(function()
        step(self, table.unpack(arguments, 1, arguments.n))
        self.busy = false
    end, {owner = self})
end

-- Plays the story of the page: the phone shares its save, the tablet takes it, both play offline, and the phone pushes first.
function TwoDevices:tell()
    self.steps = {}
    TwoDevices.check(storage.removeRemoteSlotAsync(TwoDevices.backend, TwoDevices.slot, {owner = self}):await())
    self:showGame('cloud', nil)
    for _, device in ipairs({self.phone, self.tablet}) do
        device.bytes = nil
        self:showGame(device.id, nil)
        self:showAnswer(device, nil)
    end

    self:play(self.phone)
    self:push(self.phone)
    self:pull(self.tablet)
    self:play(self.phone)
    self:play(self.tablet)
    self:push(self.phone)
    self:push(self.tablet)
end

-- Writes the slot of the device after one more day, in which it finds more of its own.
function TwoDevices:play(device)
    self:onDevice(device, function()
        local game = storage.readSlot(TwoDevices.slot)
        if game then
            game.day = game.day + 1
            game[device.finds] = game[device.finds] + 3
        else
            game = TwoDevices.firstGame
        end
        storage.writeSlot(TwoDevices.slot, game, {summary = game})
        self:addStep(string.format('%s: played day %d.', device.name, game.day))
    end)
end

function TwoDevices:push(device)
    self:onDevice(device, function()
        local answer = TwoDevices.check(storage.pushSlotAsync(TwoDevices.backend, TwoDevices.slot, {owner = self}):await())
        self:hear(device, 'push', answer)
    end)
end

function TwoDevices:pull(device)
    self:onDevice(device, function()
        local answer = TwoDevices.check(storage.pullSlotAsync(TwoDevices.backend, TwoDevices.slot, {owner = self}):await())
        self:hear(device, 'pull', answer)
    end)
end

function TwoDevices:resolve(device, choice)
    self:onDevice(device, function() self:settle(device, choice) end)
end

-- The merged save takes the most of each thing that the two devices found.
function TwoDevices:merge(device)
    self:onDevice(device, function()
        local merged = storage.readSlot(TwoDevices.slot)
        local cloud = TwoDevices.check(storage.readRemoteSlotAsync(TwoDevices.backend, TwoDevices.slot, {owner = self}):await())
        for key, value in pairs(cloud) do
            merged[key] = math.max(merged[key], value)
        end
        self:settle(device, {data = merged, summary = merged})
    end)
end

function TwoDevices:settle(device, choice)
    local answer = TwoDevices.check(storage.resolveSlotAsync(TwoDevices.backend, TwoDevices.slot, device.conflict, choice, {owner = self}):await())
    self:hear(device, 'choice', answer)
end

-- Puts the slot of the device into the storage of the app, runs its turn there and takes the slot out again.
function TwoDevices:onDevice(device, turn)
    storage.removeSlot(TwoDevices.slot)
    if device.bytes then
        storage.importSlot(TwoDevices.slot, device.bytes)
    end
    turn()
    self:showGame(device.id, storage.slotInfo(TwoDevices.slot))
    device.bytes = storage.exportSlot(TwoDevices.slot)
end

-- Adds a step on top of the list and lets the oldest one go.
function TwoDevices:addStep(text)
    table.insert(self.steps, 1, text)
    self.steps[TwoDevices.listed + 1] = nil
    self:set('steps', {text = table.concat(self.steps, '\n')})
end

-- Raises the failure of a call, since the backend in memory never refuses one.
function TwoDevices.check(answer, failure)
    if answer == nil then
        error(failure, 0)
    end
    return answer
end

function TwoDevices:hear(device, call, answer)
    self:addStep(string.format('%s: the %s answered "%s".', device.name, call, answer.state))
    self:showGame('cloud', answer.cloud)
    self:showAnswer(device, answer)
end

-- Shows the summary of a copy and the start of its id, which is the same on every device that holds this copy.
function TwoDevices:showGame(place, info)
    local game = info and info.summary
    self:set(place .. '-game', {text = game and string.format('Day %d, %d wood, %d fish', game.day, game.wood, game.fish) or 'Empty'})
    self:set(place .. '-id', {text = info and 'Copy ' .. info.id:sub(1, 6) or 'No copy yet'})
end

function TwoDevices:showAnswer(device, answer)
    local state = answer and answer.state
    device.conflict = state == 'conflict' and answer or nil
    self:set(device.id .. '-state', {text = state and state:gsub('^%l', string.upper) or 'No call yet', tone = state and TwoDevices.tones[state] or 'neutral'})
    self:set(device.id .. '-meaning', {text = state and TwoDevices.meanings[state] or ''})
    self:set(device.id .. '-question', {visible = device.conflict ~= nil})
end

return TwoDevices
