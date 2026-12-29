-- What shows over a match: the strength and the fuel of the plane, the ranking, the time, the invite code, the news, the touch controls and the question before the player leaves.
local localization = require('haylen.localization')
local ui = require('haylen.ui')

local Plane = require('rules.plane')
local Ranks = require('rules.ranks')
local preferences = require('systems.preferences')
local widgets = require('ui.widgets')

-- A connection that is back within `quietLoss` seconds is no news.
local Hud = {ranks = 5, newsTime = 2.4, quietLoss = 0.5}
Hud.__index = Hud

-- Takes the scene of the match, which the HUD hides and closes with, and what runs when the player leaves.
function Hud.new(owner, onLeave)
    local self = setmetatable({shown = {}, falls = {}, time = 0}, Hud)
    self.gui = ui.mount(ui.stack{
        onCancel = function()
            self:ask(not self.asking)
        end,
        ui.playArea{id = 'world', align = 'stretch', autofocus = true, focusRing = false},
        ui.column{
            align = 'stretch',
            padding = 28,
            gap = 14,
            ui.row{
                align = 'stretch',
                ui.button{id = 'leave', icon = 'ui/icons/leave.png', variant = 'icon', align = 'start', focusable = false, accessibilityLabel = widgets.text('touch.leave'), onClick = function()
                    self:ask(true)
                end},
                ui.spacer{grow = 1},
            },
            self:ranking(),
            ui.spacer{grow = 1},
            Hud.touchControls(),
        },
        ui.column{align = 'stretch', padding = 28, gap = 6, pointer = 'none', widgets.caption('top', 'title'), widgets.caption('note', 'button'), widgets.caption('news', 'title'), widgets.caption('more', 'heading'), ui.spacer{grow = 1}, self:gauges()},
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
            gap = 10,
            ui.image{id = 'rankCrown' .. index, image = 'ui/icons/crown.png', width = 30, height = 30, align = 'center'},
            ui.label{id = 'rankName' .. index, grow = 1, wrap = false, font = 'body'},
            ui.label{id = 'rankScore' .. index, font = 'body'},
        }
    end
    return ui.panel{id = 'ranking', visible = false, width = 330, align = 'start', gap = 2, pointer = 'none', children = rows}
end

-- The strength and the fuel sit at the bottom in the middle, close to where the eyes rest.
function Hud:gauges()
    return ui.card{
        id = 'gauges',
        visible = false,
        width = 460,
        align = 'center',
        gap = 4,
        ui.label{id = 'rank', text = '', visible = false, textAlign = 'center', align = 'stretch', wrap = false},
        ui.row{gap = 12, ui.image{image = 'ui/icons/heart.png', width = 44, height = 44, align = 'center'}, ui.progress{id = 'health', value = 1, tone = 'accent', grow = 1, height = 30, align = 'center'}},
        ui.row{gap = 12, ui.image{image = 'ui/icons/fuel.png', width = 44, height = 44, align = 'center'}, ui.progress{id = 'fuel', value = 1, tone = 'warning', grow = 1, height = 20, align = 'center'}},
    }
end

function Hud.touchControls()
    return ui.row{
        align = 'stretch',
        visible = preferences.get('touch'),
        ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, width = 700, height = 480, align = 'end'},
        ui.spacer{grow = 1},
        ui.row{
            gap = 26,
            align = 'end',
            ui.touchButton{action = 'boost', image = 'ui/icons/boost.png', accessibilityLabel = widgets.text('touch.boost'), size = 160, align = 'end', touchOnly = true},
            ui.touchButton{action = 'fire', image = 'ui/icons/fire.png', accessibilityLabel = widgets.text('touch.fire'), size = 210, align = 'end', touchOnly = true},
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

-- Writes a line that takes no room while it has nothing to say.
function Hud:write(id, text)
    self:show(id, 'visible', text ~= nil and text ~= false)
    self:show(id, 'text', text or '')
end

-- Returns the rectangles of the screen that the HUD covers, under which the names of the planes fade.
function Hud:covers()
    local covers = {}
    for _, id in ipairs({'leave', 'ranking', 'gauges'}) do
        if id == 'leave' or self.shown[id .. '.visible'] then
            covers[#covers + 1] = self.gui:bounds(id)
        end
    end
    return covers
end

function Hud:update(match, code, dt)
    local world = match.world
    self.time = math.max(0, self.time - dt)
    if world.mode == 'duel' then
        self:showDuel(world)
    else
        self:showRanking(match)
    end

    local seconds = world.mode == 'squad' and world.phase == 'play' and (world.timer + 59) // 60
    if world.mode == 'squad' then
        self:write('top', seconds and string.format('%d:%02d', seconds // 60, seconds % 60))
        self:show('top', 'color', seconds and seconds <= 10 and 'danger' or 'onAccent')
        self:write('note', code and localization.text('match.code', {code = code}))
    end
    self:showPlane(world, world.planes[match.slot], world.roster[match.slot])
    self:hearFalls(match)

    local title, text = self:news(match)
    self:write('news', title)
    self:write('more', text)
end

function Hud:showDuel(world)
    local first, second = world.roster[1], world.roster[2]
    if first and second then
        self:write('top', first.name .. '  ' .. first.score .. ' : ' .. second.score .. '  ' .. second.name)
        self:write('note', localization.text('match.round'))
    end
end

-- The five pilots with the most stars, and the own one in the last row when it is not among them.
function Hud:showRanking(match)
    local pilots = {}
    for _, pilot in pairs(match.world.roster) do
        pilots[#pilots + 1] = pilot
    end
    table.sort(pilots, function(first, second)
        if first.score ~= second.score then
            return first.score > second.score
        end
        return first.slot < second.slot
    end)
    for place, pilot in ipairs(pilots) do
        if pilot.slot == match.slot and place > Hud.ranks then
            pilots[Hud.ranks] = pilot
        end
        self.place = pilot.slot == match.slot and place or self.place
    end

    self:show('ranking', 'visible', #pilots > 0)
    for index = 1, Hud.ranks do
        local pilot = pilots[index]
        self:show('rank' .. index, 'visible', pilot ~= nil)
        if pilot then
            local own = pilot.slot == match.slot
            local name = own and index == Hud.ranks and self.place > Hud.ranks and self.place .. '. ' .. pilot.name or pilot.name
            self:show('rankName' .. index, 'text', name)
            self:show('rankName' .. index, 'color', own and 'warningText' or 'text')
            self:show('rankScore' .. index, 'text', tostring(pilot.score))
            self:show('rankCrown' .. index, 'tint', index == 1 and pilot.score > 0 and '#FFFFFFFF' or '#00FFFFFF')
        end
    end
end

function Hud:showPlane(world, plane, pilot)
    local shown = plane ~= nil and pilot ~= nil
    self:show('gauges', 'visible', shown)
    if not shown then
        return
    end

    local rank = Ranks.of(pilot.score)
    local health = plane.fallen > 0 and 0 or plane.health / Ranks[rank].health
    self:show('health', 'value', math.floor(health * 50 + 0.5) / 50)
    self:show('health', 'tone', health < 0.34 and 'danger' or 'accent')
    self:show('fuel', 'value', math.floor(plane.fuel / Plane.fuel * 50) / 50)
    self:show('fuel', 'tone', plane.dry and 'danger' or 'warning')

    if world.mode ~= 'duel' then
        local more = Ranks[rank + 1]
        self:write('rank', more and localization.text('match.rank', {rank = rank, stars = more.stars - pilot.score}) or localization.text('match.topRank', {rank = rank}))
    end
end

-- Tells the player whom it brought down and who brought it down.
function Hud:hearFalls(match)
    for slot, pilot in pairs(match.world.roster) do
        local before = self.falls[slot] or pilot.falls
        if pilot.falls ~= before then
            local other = match.world.roster[pilot.by]
            if slot == match.slot and other then
                self.title, self.text, self.time = localization.text('match.fell'), localization.text('match.by', {name = other.name}), Hud.newsTime
            elseif pilot.by == match.slot then
                self.title, self.text, self.time = nil, localization.text('match.downed', {name = pilot.name}), Hud.newsTime
            end
        end
        self.falls[slot] = pilot.falls
    end
end

-- Returns what the middle of the screen says: that the connection is lost, the countdown, who fell, who scored and who won.
function Hud:news(match)
    local world = match.world
    if (match.away or 0) > Hud.quietLoss then
        return localization.text('match.lost'), localization.text('match.returning')
    elseif world.phase == 'ready' then
        return tostring((world.timer + 49) // 50), Hud.isNew(world) and localization.text('modes.' .. world.mode .. '.goal') or nil
    elseif world.phase == 'play' then
        if self.time > 0 then
            return self.title, self.text
        end
        local started = world.mode == 'duel' and world.time < 50 or world.mode == 'squad' and world.timer > 10750
        return started and localization.text('match.go') or nil
    end

    local winner = world.roster[world.winner]
    if world.phase == 'over' then
        return winner and localization.text('match.wins', {name = winner.name}) or localization.text('match.draw')
    end
    return winner and localization.text('match.scores', {name = winner.name}) or localization.text('match.nobody')
end

-- Tells whether nobody scored yet, so only the first round of a match says what it is about.
function Hud.isNew(world)
    for _, pilot in pairs(world.roster) do
        if pilot.score > 0 then
            return false
        end
    end
    return true
end

function Hud:close()
    self.gui:close()
end

return Hud
