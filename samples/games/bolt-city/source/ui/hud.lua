-- The heads-up display of the game: the hearts, the weapons with their ammunition and the task on the left, the round map with the hour and the relays on the right, the action of the moment under the middle and the touch controls at the bottom. The city itself is a play area, which keeps the keys and the gamepad for the game.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local system = require('haylen.system')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Chart = require('ui.chart')
local config = require('config')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

local Hud = haylen.class('Hud')

Hud.tones = {ready = 'success', repaired = 'success', won = 'success', failed = 'danger', carried = 'warning'}

-- The label of the top button of a gamepad, which acts, by the labels that the gamepad carries.
Hud.gamepadKeys = {letters = 'Y', swappedLetters = 'X', shapes = '△', unknown = '▲'}

-- The buttons of a remote: play gets out of a car, whose gas is the select button, which does everything else.
Hud.remoteKeys = {leave = 'Play', upright = 'Play', other = 'OK'}

Hud.weaponNames = {'bolt', 'bubble', 'frost', 'rocket'}
Hud.pickedWeapon = {padding = {6, 8}, radius = 14, background = '#402F86F6', border = {width = 3, color = '#FFFFC93C'}}
Hud.otherWeapon = {padding = {6, 8}, radius = 14, opacity = 0.5, border = {width = 3, color = '#00FFFFFF'}}

-- The radius of the round map, its distance from the edges and the size of a meter on foot and in a car.
Hud.map = {radius = 128, margin = 32, foot = 1.7, car = 0.95}

function Hud.touchControls()
    return ui.row{
        id = 'touch',
        align = 'stretch',
        alignItems = 'end',
        visible = preferences.get('touch'),
        ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, width = 720, height = 420},
        ui.spacer{grow = 1},
        ui.touchButton{id = 'touchAct', action = 'act', image = widgets.icon('hand'), accessibilityLabel = widgets.text('touch.act'), size = 150, touchOnly = true, visible = false},
        ui.touchButton{id = 'touchHandBrake', action = 'handBrake', image = widgets.icon('hand-brake'), accessibilityLabel = widgets.text('touch.handBrake'), size = 110, margin = {0, 60, 230, 0}, touchOnly = true, visible = false},
        ui.touchButton{id = 'touchBrake', action = 'brake', image = widgets.icon('brake'), accessibilityLabel = widgets.text('touch.brake'), size = 170, touchOnly = true, visible = false},
        ui.touchButton{id = 'touchGas', action = 'gas', image = widgets.icon('gas'), accessibilityLabel = widgets.text('touch.gas'), size = 190, touchOnly = true, visible = false},
        ui.touchButton{id = 'touchWeapon', action = 'nextWeapon', image = widgets.icon('weapon-bolt'), accessibilityLabel = widgets.text('touch.weapon'), size = 140, touchOnly = true},
        ui.touchButton{id = 'touchJump', action = 'jump', image = widgets.icon('jump'), accessibilityLabel = widgets.text('touch.jump'), size = 160, touchOnly = true},
        ui.touchButton{id = 'touchFire', action = 'fire', image = widgets.icon('fire'), accessibilityLabel = widgets.text('touch.fire'), size = 190, touchOnly = true},
    }
end

function Hud.hearts()
    local hearts = {}
    for index = 1, config.player.hearts do
        hearts[index] = ui.icon{id = 'heart' .. index, image = widgets.icon('heart'), size = 48}
    end
    return ui.row{gap = 6, class = 'chip', align = 'start', children = hearts}
end

-- The weapons in the order of their keys, each over what is left of its ammunition. The one in the hand shows whole and the others faded.
function Hud.weapons()
    local weapons = {}
    for index, name in ipairs(Hud.weaponNames) do
        weapons[index] = ui.column{id = 'weapon' .. index, gap = 4, alignItems = 'center', ui.icon{image = widgets.icon('weapon-' .. name), size = 52}, ui.progress{id = 'ammo' .. index, width = 60, height = 12, value = 1}}
    end
    return ui.row{gap = 14, class = 'chip', align = 'start', children = weapons}
end

function Hud.taskPanel()
    return ui.column{
        id = 'task',
        class = 'chip',
        gap = 2,
        width = 560,
        ui.label{id = 'taskTitle', color = 'textMuted', wrap = false},
        ui.label{id = 'taskText', font = 'button'},
        ui.label{id = 'taskTime', font = 'heading', color = 'warningText', wrap = false, visible = false},
    }
end

function Hud:init(city, onPause)
    self.city = city
    self.shown = {}
    self.chart = Chart(city)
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
                    Hud.weapons(),
                    Hud.taskPanel(),
                },
                ui.spacer{grow = 1},
                ui.row{gap = 12, class = 'chip', alignItems = 'center', ui.icon{id = 'sky', image = widgets.icon('sun'), size = 44}, ui.label{id = 'hour', font = 'button', wrap = false}},
                ui.row{gap = 12, class = 'chip', alignItems = 'center', ui.icon{image = widgets.icon('relay'), size = 44}, ui.label{id = 'relays', font = 'button', wrap = false}},
                ui.button{id = 'pause', icon = widgets.icon('pause'), variant = 'icon', accessibilityLabel = widgets.text('pause.title'), onClick = function()
                    sound.play('click')
                    onPause()
                end},
                ui.spacer{width = Hud.map.radius * 2 + 8},
            },
            ui.spacer{grow = 1},
            Hud.touchControls(),
        },

        -- The notices stand under the hour and the relays, which they would cover on a narrow screen.
        ui.column{id = 'news', anchor = 'stretch', margin = {104, 0, 0, 0}},

        -- The speed and what the mechanic may do stand at the bottom, under the mechanic and between the touch controls.
        ui.column{
            anchor = 'bottom',
            margin = 32,
            gap = 12,
            ui.row{id = 'speed', align = 'center', gap = 10, class = 'chip', visible = false, ui.icon{image = widgets.icon('wheel'), size = 40}, ui.label{id = 'speedText', font = 'button', wrap = false}},
            ui.row{id = 'prompt', align = 'center', gap = 14, class = 'chip', visible = false, ui.label{id = 'promptKey', font = 'button', class = 'key', wrap = false}, ui.label{id = 'promptText', font = 'button', wrap = false}},
        },
    }, {owner = self})
    ui.setMessageArea{gui = self.gui, id = 'news'}
    self:update()
end

-- Sets a property only when it changed, so the display does no work on quiet frames. Translations compare by the plain value they show.
function Hud:show(id, key, value, compared)
    local place = id .. '.' .. key
    if compared == nil then
        compared = value
    end
    if self.shown[place] ~= compared then
        self.shown[place] = compared
        self.gui:set(id, {[key] = value})
    end
end

function Hud:update()
    local city = self.city
    for index = 1, config.player.hearts do
        self:show('heart' .. index, 'image', widgets.icon(index <= city.player.hearts and 'heart' or 'heart-empty'))
    end
    for index, weapon in ipairs(city.arsenal.weapons) do
        self:show('ammo' .. index, 'value', math.floor(weapon:share() * 50) / 50)
        local picked = index == city.arsenal.index
        self:show('weapon' .. index, 'style', picked and Hud.pickedWeapon or Hud.otherWeapon, picked)
    end
    self:show('touchWeapon', 'image', widgets.icon('weapon-' .. city.arsenal:current().name))

    local sky = city.weather.storm > 0.3 and 'rain' or city.clock:darkness() > 0.5 and 'moon' or 'sun'
    self:show('sky', 'image', widgets.icon(sky))
    self:show('hour', 'text', city.clock:text())
    local repaired = city.missions:repaired()
    self:show('relays', 'text', widgets.text('hud.relays', {done = repaired, all = #config.districts}), repaired)
    self:showTask()
    self:showCar()
    self:showPrompt()
end

function Hud:showTask()
    local missions = self.city.missions
    local key, numbers, left = missions:status()
    local place = missions:isOver() and 'done' or missions:district().name
    self:show('taskTitle', 'text', widgets.text('district.' .. place), place)
    local compared = key
    for _, name in ipairs({'stop', 'hits', 'beaten'}) do
        compared = compared .. ':' .. (numbers[name] or '')
    end
    self:show('taskText', 'text', widgets.text(key, numbers), compared)
    self:show('taskTime', 'visible', left ~= nil)
    if left then
        local seconds = math.max(0, math.ceil(left))
        self:show('taskTime', 'text', string.format('%d:%02d', seconds // 60, seconds % 60))
    end
end

function Hud:showCar()
    local car = self.city.player.car
    self:show('speed', 'visible', car ~= nil)
    if car then
        self:show('speedText', 'text', string.format('%d km/h', math.floor(car.speed * 3.6 + 0.5)))
    end
    self:show('touchGas', 'visible', car ~= nil)
    self:show('touchBrake', 'visible', car ~= nil)
    self:show('touchHandBrake', 'visible', car ~= nil)
    self:show('touchFire', 'visible', car == nil)
    self:show('touchJump', 'visible', car == nil)
    self:show('touchWeapon', 'visible', car == nil)
end

-- Whether the player holds the remote of a television, which presses keys on Android TV and is a gamepad without a maker's labels on the Apple TV.
function Hud.hasRemote()
    local device = input.lastDevice()
    return system.info().deviceKind == 'tv' and (device == 'keyboardMouse' or device == 'gamepad' and input.gamepadLabels() == 'unknown')
end

-- The label of the button that does what the prompt names.
function Hud.actKey(prompt)
    if Hud.hasRemote() then
        return Hud.remoteKeys[prompt] or Hud.remoteKeys.other
    end
    local device = input.lastDevice()
    if device == 'gamepad' then
        return Hud.gamepadKeys[input.gamepadLabels()]
    end
    return device == 'keyboardMouse' and 'E' or ''
end

function Hud:showPrompt()
    local prompt = self.city.prompt
    self:show('prompt', 'visible', prompt ~= nil)
    self:show('touchAct', 'visible', prompt ~= nil)
    if prompt then
        local key = Hud.actKey(prompt)
        self:show('promptKey', 'text', key)
        self:show('promptKey', 'visible', key ~= '')
        self:show('promptText', 'text', widgets.text('act.' .. prompt), prompt)
    end
end

-- Draws the round map in the corner, over the picture.
function Hud:draw()
    if not self.gui.visible then
        return
    end
    graphics2d.beginScreen()
    local area = viewport.safeRect()
    local radius, margin = Hud.map.radius, Hud.map.margin
    local rect = {area.x + area.width - margin - radius * 2, area.y + margin, radius * 2, radius * 2}
    local player = self.city.player
    self.chart:draw(rect, radius, player.position, player.car and Hud.map.car or Hud.map.foot)
end

function Hud:notice(key)
    ui.showMessage{text = widgets.text('notice.' .. key), tone = Hud.tones[key], position = 'top', duration = 5, owner = self.gui}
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
