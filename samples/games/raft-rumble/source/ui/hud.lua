-- What shows over a match: the scores, the time, the invite code, the news of a round, the touch controls and the question before the player leaves.
local localization = require('haylen.localization')
local ui = require('haylen.ui')

local Riders = require('view.riders')
local preferences = require('systems.preferences')
local widgets = require('ui.widgets')

local Hud = {ranks = 5}
Hud.__index = Hud

-- Takes the scene of the match, which the HUD hides and closes with, and what runs when the player leaves.
function Hud.new(owner, onLeave)
    local self = setmetatable({shown = {}}, Hud)
    self.gui = ui.mount(ui.stack{
        onCancel = function()
            self:ask(not self.asking)
        end,
        ui.playArea{id = 'world', align = 'stretch', autofocus = true, focusRing = false},
        ui.column{
            align = 'stretch',
            padding = 32,
            ui.row{
                align = 'stretch',
                gap = 24,
                ui.button{id = 'leave', icon = 'ui/icons/leave.svg', variant = 'icon', align = 'start', focusable = false, accessibilityLabel = widgets.text('match.leave'), onClick = function()
                    self:ask(true)
                end},
                ui.spacer{grow = 1},
                self:ranking(),
            },
            ui.spacer{grow = 1},
            Hud.touchControls(),
        },
        ui.column{align = 'stretch', padding = 32, gap = 6, pointer = 'none', widgets.caption('top', 'title'), widgets.caption('note', 'button')},
        ui.column{align = 'center', padding = {top = 400}, pointer = 'none', widgets.banner('news', '', 'onAccent')},
        self:question(onLeave),
    }, {owner = owner})
    return self
end

function Hud:ranking()
    local rows = {}
    for index = 1, Hud.ranks do
        rows[index] = ui.row{
            id = 'rank' .. index,
            visible = false,
            gap = 12,
            ui.image{id = 'rankColor' .. index, image = 'ui/dot.svg', width = 26, height = 26, align = 'center'},
            ui.label{id = 'rankName' .. index, grow = 1, wrap = false},
            ui.label{id = 'rankScore' .. index, font = 'button'},
        }
    end
    return ui.panel{id = 'ranking', visible = false, width = 340, align = 'start', gap = 6, pointer = 'none', children = rows}
end

function Hud.touchControls()
    return ui.row{
        align = 'stretch',
        visible = preferences.get('touch'),
        ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, width = 720, height = 440, align = 'end'},
        ui.spacer{grow = 1},
        ui.row{
            gap = 28,
            align = 'end',
            ui.touchButton{action = 'guard', image = 'ui/icons/guard.svg', accessibilityLabel = widgets.text('touch.guard'), size = 150, align = 'end', touchOnly = true},
            ui.touchButton{action = 'dash', image = 'ui/icons/dash.svg', accessibilityLabel = widgets.text('touch.dash'), size = 200, align = 'end', touchOnly = true},
        },
    }
end

function Hud:question(onLeave)
    return ui.panel{
        id = 'question',
        visible = false,
        width = 640,
        align = 'center',
        gap = 20,
        ui.label{text = widgets.text('match.leaveTitle'), font = 'heading', textAlign = 'center', align = 'stretch'},
        widgets.button('stay', 'match.stay', function()
            self:ask(false)
        end),
        widgets.button('go', 'match.leave', onLeave, {variant = 'destructive', sound = 'back'}),
    }
end

-- The match goes on behind the question, since the others do not wait.
function Hud:ask(asking)
    self.asking = asking
    self.gui:set('question', {visible = asking})
    self.gui:command(asking and 'stay' or 'world', 'focus')
end

-- Sets a property only when it changed, so the HUD does no work on quiet frames.
function Hud:show(id, key, value)
    local shown = id .. '.' .. key
    if self.shown[shown] ~= value then
        self.shown[shown] = value
        self.gui:set(id, {[key] = value})
    end
end

function Hud:update(match, code)
    local world = match.world
    if world.mode == 'duel' then
        self:showDuel(world)
    else
        self:showRanking(match)
    end

    local seconds = world.mode == 'party' and world.phase == 'play' and (world.timer + 59) // 60
    if world.mode == 'party' then
        self:show('top', 'text', seconds and string.format('%d:%02d', seconds // 60, seconds % 60) or '')
        self:show('top', 'color', seconds and seconds <= 10 and 'danger' or 'onAccent')
        self:show('note', 'text', code and localization.text('match.code', {code = code}) or '')
    end
    self:show('news', 'text', Hud.news(world))
end

function Hud:showDuel(world)
    local first, second = world.riders[1], world.riders[2]
    if first and second then
        self:show('top', 'text', first.name .. '  ' .. first.score .. ' : ' .. second.score .. '  ' .. second.name)
        self:show('note', 'text', localization.text('match.round'))
    end
end

function Hud:showRanking(match)
    local riders = {}
    for _, rider in pairs(match.world.riders) do
        riders[#riders + 1] = rider
    end
    table.sort(riders, function(first, second)
        if first.score ~= second.score then
            return first.score > second.score
        end
        return first.slot < second.slot
    end)

    self:show('ranking', 'visible', #riders > 0)
    for index = 1, Hud.ranks do
        local rider = riders[index]
        self:show('rank' .. index, 'visible', rider ~= nil)
        if rider then
            self:show('rankName' .. index, 'text', rider.name)
            self:show('rankName' .. index, 'color', rider.slot == match.slot and 'warningText' or 'text')
            self:show('rankScore' .. index, 'text', tostring(rider.score))
            self:show('rankColor' .. index, 'tint', Riders.color(rider.slot))
        end
    end
end

-- Returns what the middle of the screen says: the countdown, who scored and who won.
function Hud.news(world)
    if world.phase == 'ready' then
        return tostring(world.timer // 34 + 1)
    elseif world.phase == 'play' then
        local started = world.mode == 'duel' and world.time < 45 or world.mode == 'party' and world.timer > 5355
        return started and localization.text('match.go') or ''
    end

    local winner = world.riders[world.winner]
    if world.phase == 'over' then
        return winner and localization.text('match.wins', {name = winner.name}) or localization.text('match.draw')
    end
    return winner and localization.text('match.scores', {name = winner.name}) or localization.text('match.nobody')
end

function Hud:close()
    self.gui:close()
end

return Hud
