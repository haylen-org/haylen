-- The heads-up display of a voyage: the hearts and the oil aboard on the left, the day and the beacons on the right, the action of the moment under the middle and the touch controls at the bottom. The world itself is a play area, which keeps the keys and the gamepad for the game.
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Boat = require('entities.boat')
local config = require('config')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Hud = haylen.class('Hud')

Hud.tones = {won = 'success', lit = 'success', dawn = 'success', tide = 'warning', dusk = 'warning', night = 'danger', claws = 'warning', thief = 'danger', buried = 'warning', returned = 'success'}

-- The label of the top button of a gamepad, which acts, by the labels that the gamepad carries.
Hud.gamepadKeys = {letters = 'Y', swappedLetters = 'X', shapes = '△', unknown = '▲'}

function Hud.touchControls()
    return ui.row{
        id = 'touch',
        align = 'stretch',
        alignItems = 'end',
        visible = preferences.get('touch'),
        ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, width = 720, height = 420},
        ui.spacer{grow = 1},
        ui.touchButton{id = 'touchAct', action = 'act', image = widgets.icon('hand'), accessibilityLabel = widgets.text('touch.act'), size = 150, touchOnly = true, visible = false},
        ui.touchButton{action = 'strike', image = widgets.icon('pole'), accessibilityLabel = widgets.text('touch.strike'), size = 170, touchOnly = true},
        ui.touchButton{action = 'jump', image = widgets.icon('jump'), accessibilityLabel = widgets.text('touch.jump'), size = 190, touchOnly = true},
    }
end

function Hud.hearts()
    local hearts = {}
    for index = 1, config.player.hearts do
        hearts[index] = ui.icon{id = 'heart' .. index, image = widgets.icon('heart'), size = 52}
    end
    return ui.row{gap = 6, class = 'chip', align = 'start', children = hearts}
end

function Hud:init(cove, onPause)
    self.cove = cove
    self.shown = {}
    self.gui = ui.mount(ui.stack{
        align = 'stretch',
        onCancel = onPause,
        ui.playArea{id = 'world', anchor = 'stretch', anchorTo = 'screen', autofocus = true, focusRing = false},
        ui.column{
            anchor = 'stretch',
            padding = 32,
            ui.row{
                align = 'stretch',
                alignItems = 'start',
                gap = 20,
                ui.column{
                    gap = 12,
                    Hud.hearts(),
                    ui.row{id = 'cargo', gap = 12, class = 'chip', align = 'start', visible = false, ui.icon{image = widgets.icon('barrel'), size = 44}, ui.label{id = 'cargoText', wrap = false}},
                },
                ui.spacer{grow = 1},
                ui.row{
                    gap = 14,
                    class = 'chip',
                    ui.icon{id = 'phaseIcon', image = widgets.icon('sun'), size = 52},
                    ui.column{gap = 0, ui.label{id = 'day', font = 'button', wrap = false}, ui.label{id = 'phase', color = 'textMuted', wrap = false}},
                },
                ui.row{gap = 12, class = 'chip', ui.icon{image = widgets.icon('flame'), size = 52}, ui.label{id = 'beacons', font = 'button', wrap = false}},
                ui.button{id = 'pause', icon = widgets.icon('pause'), variant = 'icon', accessibilityLabel = widgets.text('pause.title'), onClick = function()
                    sound.play('click')
                    onPause()
                end},
            },
            ui.spacer{grow = 1},
            ui.row{id = 'prompt', align = 'center', gap = 14, class = 'chip', visible = false, ui.label{id = 'promptKey', font = 'button', class = 'key', wrap = false}, ui.label{id = 'promptText', font = 'button', wrap = false}},
            Hud.touchControls(),
        },
    }, {owner = self})
    self:update()
end

-- Sets a property only when it changed, so the display does no work on quiet frames. Translations compare by the plain value they show.
function Hud:show(id, key, value, compared)
    local place = id .. '.' .. key
    compared = compared or value
    if self.shown[place] ~= compared then
        self.shown[place] = compared
        self.gui:set(id, {[key] = value})
    end
end

function Hud:update()
    local cove = self.cove
    for index = 1, config.player.hearts do
        self:show('heart' .. index, 'image', widgets.icon(index <= cove.player.health and 'heart' or 'heart-empty'))
    end

    local cargo = #cove.boat.cargo
    self:show('cargo', 'visible', cargo > 0 or cove.player.boat ~= nil)
    self:show('cargoText', 'text', widgets.text('hud.oil', {count = cargo, room = #Boat.berths}), cargo)

    local cycle = cove.cycle
    local left = math.ceil(cycle:secondsLeft())
    local time = string.format('%d:%02d', left // 60, left % 60)
    self:show('day', 'text', widgets.text('hud.day', {day = cycle.day}), cycle.day)
    self:show('phase', 'text', widgets.text('hud.next.' .. cycle.phase, {time = time}), cycle.phase .. time)
    self:show('phaseIcon', 'image', widgets.icon((cycle.phase == 'night' or cycle.phase == 'dusk') and 'moon' or 'sun'))

    local lit = cove:litCount()
    self:show('beacons', 'text', widgets.text('hud.beacons', {lit = lit, all = #cove.beacons}), lit)
    self:showPrompt()
end

function Hud.actKey()
    local device = input.lastDevice()
    if device == 'gamepad' then
        return Hud.gamepadKeys[input.gamepadLabels()]
    end
    return device == 'keyboardMouse' and 'E' or ''
end

function Hud:showPrompt()
    local prompt = self.cove.prompt
    self:show('prompt', 'visible', prompt ~= nil)
    self:show('touchAct', 'visible', prompt ~= nil)
    if prompt then
        local key = Hud.actKey()
        self:show('promptKey', 'text', key)
        self:show('promptKey', 'visible', key ~= '')
        self:show('promptText', 'text', widgets.text('act.' .. prompt), prompt)
    end
end

function Hud:notice(key, arguments)
    ui.showMessage{text = widgets.text('notice.' .. key, arguments), tone = Hud.tones[key], position = 'top', duration = 4, owner = self.gui}
end

function Hud:setVisible(visible)
    self.gui.visible = visible
    if visible then
        self.gui:set('touch', {visible = preferences.get('touch')})
        self.gui:command('world', 'focus')
    end
end

function Hud:close()
    self.gui:close()
end

return Hud
