-- The counters in the top left corner of the safe area and the buttons in its top right corner.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local config = require('config')

local hud = {}
hud.__index = hud

-- The button of the modes shows only where the strip exists, and the button that quits only where a quit closes the app.
function hud.new(owner, canStrip, actions)
    local self = setmetatable({shown = {}, canStrip = canStrip}, hud)
    self.gui = ui.mount(ui.stack{
        onCancel = actions.leave,
        ui.panel{
            id = 'stats',
            anchor = 'topLeft',
            margin = 8,
            ui.row{
                gap = 8,
                minHeight = 44,
                ui.icon{id = 'coin', image = 'images/icon-coin.png'},
                ui.label{id = 'gold', text = 0, font = 'button', minWidth = 40},
                ui.icon{image = 'images/icon-skull.png'},
                ui.label{id = 'defeated', text = 0, font = 'button', minWidth = 40},
                ui.icon{image = 'images/icon-sword.png'},
                ui.label{id = 'level', text = 1, font = 'button', minWidth = 24},
                ui.icon{image = 'images/icon-heart.png'},
                ui.progress{id = 'health', tone = 'success', width = 150},
            },
        },
        ui.panel{
            id = 'actions',
            anchor = 'topRight',
            margin = 8,
            ui.row{
                id = 'buttons',
                wrap = true,
                gap = 6,
                ui.button{id = 'sword', icon = 'images/icon-sword.png', onClick = actions.sword},
                ui.button{id = 'potion', icon = 'images/icon-potion.png', onClick = actions.potion},
                ui.button{id = 'mode', visible = canStrip, onClick = actions.mode},
                ui.button{id = 'quit', visible = haylen.canQuit(), icon = 'images/icon-close.png', variant = 'icon', tooltip = 'Quit', onClick = actions.quit},
            },
        },
    }, {owner = owner})
    return self
end

-- Sets the properties of a node only when the value behind them changed, instead of on every frame.
function hud:show(id, value, properties)
    if self.shown[id] ~= value then
        self.shown[id] = value
        self.gui:set(id, properties)
    end
end

function hud:refresh(quest, strip)
    local health = quest.hero.health
    local share = health / config.hero.health
    local cost = quest:swordCost()
    local canUpgrade = quest.gold >= cost
    local canDrink = quest:canDrinkPotion()
    self:show('gold', quest.gold, {text = quest.gold})
    self:show('defeated', quest.defeated, {text = quest.defeated})
    self:show('level', quest.sword, {text = quest.sword})
    self:show('health', health, {value = share, text = health .. ' / ' .. config.hero.health, tone = share > 0.5 and 'success' or (share > 0.25 and 'warning' or 'danger')})
    local sword = 'Sword level ' .. (quest.sword + 1) .. ' for ' .. cost .. ' gold'
    self:show('sword', cost .. tostring(canUpgrade), {text = cost .. 'g', enabled = canUpgrade, tooltip = sword, accessibilityLabel = sword})
    local potion = 'A potion heals ' .. config.shop.heal .. ' for ' .. config.shop.potion .. ' gold'
    self:show('potion', canDrink, {text = config.shop.potion .. 'g', enabled = canDrink, tooltip = potion, accessibilityLabel = potion})
    -- The strip leaves the keyboard and the gamepad to the app in front, while the window mode takes them for its buttons.
    self:show('buttons', strip, {focusable = not strip})
    self:show('mode', strip, {
        text = strip and 'Window' or 'Strip',
        icon = strip and 'images/icon-window.png' or 'images/icon-strip.png',
        tooltip = strip and 'Show the quest in a normal window' or 'Send the quest back above the taskbar',
    })
    if not strip and input.lastDevice() == 'gamepad' and ui.focusOwner() == 'none' then
        self:focusFirst({{'sword', canUpgrade}, {'potion', canDrink}, {'mode', self.canStrip}, {'quit', haylen.canQuit()}})
    end
end

-- Gives a player of a gamepad the first button that can be pressed, since the buttons of the shop come and go with the gold.
function hud:focusFirst(buttons)
    for _, button in ipairs(buttons) do
        if button[2] then
            self.gui:command(button[1], 'focus')
            return
        end
    end
end

-- Keeps the panels inside the area the quest plays in, whose distances from the edges of the visible area turn into margins in the units of the interface, 8 units inside it.
function hud:place(area)
    local visible = viewport.visibleRect()
    local scale = ui.scaling().units
    local inset = 8
    local margins = {(area.y - visible.y) / scale + inset, (visible:right() - area:right()) / scale + inset, (visible:bottom() - area:bottom()) / scale + inset, (area.x - visible.x) / scale + inset}
    local key = table.concat(margins, ' ')
    if self.placed ~= key then
        self.placed = key
        self.gui:set('stats', {margin = margins})
        self.gui:set('actions', {margin = margins})
    end
end

-- Returns the center of the coin icon, where the coins fly to.
function hud:counter()
    local area = self.gui:bounds('coin')
    return area.x + area.width / 2, area.y + area.height / 2
end

function hud:pulse(id)
    tween.fromTo(self.gui:transform(id), 0.25, {scale = m.vec2(1.5, 1.5)}, {scale = m.vec2(1, 1)}, {ease = 'quadOut', overwrite = true})
end

-- Adds the two panels, once drawn, to the regions that keep the mouse.
function hud:collectRegions(regions)
    for _, id in ipairs({'stats', 'actions'}) do
        local area = self.gui:bounds(id)
        if area then
            regions[#regions + 1] = area
        end
    end
end

return hud
