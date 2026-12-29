-- The pause menu over the dimmed run. It pauses the engine while it is open and runs only while the engine is paused, so the run below stands still.
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local sound = require('systems.sound')
local widgets = require('ui.widgets')

local pause = {}
pause.__index = pause

function pause.new(run)
    return setmetatable({run = run, transparent = true, processMode = 'whenPaused'}, pause)
end

function pause:enter()
    haylen.setPaused(true)
    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 64,
        onCancel = function()
            sound.play('back')
            self:close()
        end,
        ui.panel{
            width = 640,
            align = 'center',
            gap = 20,
            ui.label{text = widgets.text('pause.title'), font = 'title', textAlign = 'center', align = 'center'},
            widgets.button('resume', 'pause.resume', function()
                self:close()
            end),
            widgets.button('settings', 'pause.settings', function()
                scene.push(require('scenes.settings').new())
            end, {variant = 'default'}),
            widgets.button('quit', 'pause.quit', function()
                self.run:leave(require('scenes.menu').new())
                self:close()
            end, {variant = 'destructive', sound = 'back'}),
        },
    })
    self.gui:command('resume', 'focus')
end

function pause:close()
    if not self.closing then
        self.closing = true
        scene.pop()
    end
end

function pause:exit()
    self.gui:close()
    haylen.setPaused(false)
end

function pause:covered()
    self.gui.visible = false
end

function pause:uncovered()
    self.gui.visible = true
end

-- The GUI takes Escape and the east button for `onCancel`, so the pause action hears the Start button here.
function pause:update(dt)
    if input.pressed('pause') then
        sound.play('back')
        self:close()
    end
end

return pause
