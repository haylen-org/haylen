-- The saved game: the story, the place of the mechanic and of the cars, the hour and what was moved in the districts, all in one slot.
local log = require('haylen.log')
local storage = require('haylen.storage')

local Saves = {slot = 'city'}

-- Returns the saved game, or `nil` when nothing was saved yet.
function Saves.read()
    return storage.slotExists(Saves.slot) and storage.readSlot(Saves.slot) or nil
end

function Saves.exists()
    return storage.slotExists(Saves.slot)
end

-- Writes a game without holding the frame up. The summary carries the relays that work. Nothing is written while the storage holds no user data, as in a second tab of a browser, which the title tells the player.
function Saves.write(data, owner)
    if storage.refusal() then
        return
    end

    storage.writeSlotAsync(Saves.slot, data, {summary = {relays = data.story.index - 1}, owner = owner}):catch(function(message)
        log.warning('The game was not saved: ' .. message)
    end)
end

function Saves.remove()
    storage.removeSlot(Saves.slot)
end

return Saves
