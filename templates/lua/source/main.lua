-- The starter app of Haylen: a logo, a title, a button that counts the presses and the answer of the plugin `app` of `plugins/app`, the native code of the app.
local app = require('app')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Home = {}
Home.__index = Home

function Home.new()
    return setmetatable({presses = 0, echoes = 0, answer = 'Asking the native code of the platform.'}, Home)
end

function Home:enter()
    self.gui = ui.mount(ui.column{
        align = 'center',
        gap = 32,
        ui.image{image = 'logo.png', width = 256, height = 256, align = 'center'},
        ui.label{text = haylen.config.name, font = 'title', align = 'center'},
        ui.label{text = 'Made with Haylen ' .. haylen.version .. ' on "' .. haylen.platform .. '"', color = 'textMuted', align = 'center'},
        ui.button{id = 'press', text = 'Press me', variant = 'primary', align = 'center', onClick = function()
            self:press()
        end},
        ui.label{id = 'presses', text = 'Nobody pressed the button yet.', align = 'center'},
        ui.label{id = 'native', text = self.answer, color = 'textMuted', align = 'center'},
    })

    -- Gamepads and TV remotes move the focus, so the button starts with it.
    self.gui:command('press', 'focus')
    self:echo()
end

function Home:press()
    self.presses = self.presses + 1
    local text = self.presses == 1 and 'Pressed once.' or ('Pressed ' .. self.presses .. ' times.')
    self.gui:set('presses', {text = text})
end

-- Calls `app.echo` of the plugin `app`, which the native code of the platform answers with the same message: Swift in `plugins/app/apple/` on Apple platforms, Kotlin in `plugins/app/android/` on Android, JavaScript in `plugins/app/web/` on the web and the engine part in `plugins/app/engine/` on Windows and Linux. After each answer the native code sends `app.echoed`.
function Home:echo()
    app.on('echoed', function()
        self.echoes = self.echoes + 1
        self:showAnswer()
    end, {owner = self})
    haylen.spawn(function()
        local answer, message = app.echoAsync('Hello from Lua.'):await()
        self.answer = answer and ('The native code answered "' .. answer.message .. '"') or ('The native code did not answer: ' .. message)
        self:showAnswer()
    end, {owner = self})
end

function Home:showAnswer()
    local text = self.answer
    if self.echoes > 0 then
        text = text .. ' and sent ' .. self.echoes .. (self.echoes == 1 and ' event.' or ' events.')
    end
    self.gui:set('native', {text = text})
end

function Home:exit()
    self.gui:close()
end

scene.push(Home.new())
