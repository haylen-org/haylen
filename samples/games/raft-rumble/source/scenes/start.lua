-- The ways into a mode: alone against bots, with friends by an invite code or in the arena of the server.
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Start = {}
Start.__index = Start

function Start.new(mode, menu)
    return setmetatable({mode = mode, menu = menu, transparent = true, code = ''}, Start)
end

function Start:enter()
    window.setBackLeavesApp(false)
    local ways = self.mode == 'arena' and {self:way('enter', 'start.enter')} or self:invitation()
    ways[#ways + 1] = self:way('practice', 'start.practice', 'default')

    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 48,
        onCancel = function()
            sound.play('back')
            self:close()
        end,
        ui.panel{
            width = 800,
            gap = 22,
            ui.label{text = widgets.text('modes.' .. self.mode .. '.title'), font = 'title', textAlign = 'center', align = 'stretch'},
            ui.label{text = widgets.text('modes.' .. self.mode .. '.text'), color = 'textMuted', textAlign = 'center', align = 'stretch'},
            ui.column{gap = 18, children = ways},
            widgets.button('back', 'start.back', function()
                self:close()
            end, {variant = 'default', sound = 'back'}),
        },
    }, {owner = self})
    self.gui:command(self.mode == 'arena' and 'enter' or 'host', 'focus')
end

function Start:way(way, key, variant)
    return widgets.button(way, key, function()
        self:play(way)
    end, {variant = variant, sound = 'confirm'})
end

-- A friend plays from the code that the host reads out, which the other one types here.
function Start:invitation()
    return {
        self:way('host', self.mode == 'party' and 'start.hostParty' or 'start.host'),
        ui.row{
            gap = 18,
            ui.textField{
                id = 'code',
                grow = 1,
                placeholder = widgets.text('start.code'),
                maxLength = 12,
                autocapitalize = 'characters',
                returnKey = 'go',
                onChange = function(event)
                    self.code = event.value
                end,
                onSubmit = function()
                    self:join()
                end,
            },
            widgets.button('join', 'start.join', function()
                self:join()
            end, {width = 230, sound = 'confirm'}),
        },
    }
end

function Start:join()
    self.code = self.code:gsub('%s', ''):upper()
    if self.code == '' then
        self.gui:command('code', 'focus')
    else
        self:play('join')
    end
end

function Start:play(way)
    scene.replace(require('scenes.match').new({mode = self.mode, way = way, code = self.code}), {duration = 0.6, color = '#FF1E1B33'})
end

function Start:close()
    if not self.closing then
        self.closing = true
        scene.pop()
    end
end

function Start:update(dt)
    self.menu:update(dt)
end

return Start
