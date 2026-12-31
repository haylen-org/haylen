-- The app of the plugin library check of the web: it calls the engine part that the page loaded as a side module and restarts at the key R, so a new engine takes the same module, while `haylen engine test --target web --dynamic-runtime` reads what the engine part answered, or that none did.
local async = require('async')
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local plugin = require('loaded-part')
local scene = require('haylen.scene')

local LibraryCheck = {}

function LibraryCheck.ask()
    local answered, answer = pcall(function()
        return plugin.doubleAsync(21):await()
    end)
    if not answered then
        log.info('No engine part answered: ' .. answer.message)
        return
    end

    log.info(string.format('The engine part answered %d in frame %s.', answer.value, answer.frame > 0 and 'one or later' or 'zero'))
end

-- The app starts before its first frame, so it asks in its second one, when the hook of the engine part has counted a frame.
function LibraryCheck.update(self)
    self.frames = self.frames + 1
    if self.frames == 2 then
        async.spawn(LibraryCheck.ask)
    end

    if input.keyPressed('r') then
        haylen.requestRestart()
    end
end

scene.push({frames = 0, update = LibraryCheck.update})
