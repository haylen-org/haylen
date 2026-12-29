-- A match from its first connection to the last fall. It plays bots on this device or an online match through its entry, and draws all of them alike.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local Command = require('rules.command')
local Controls = require('systems.controls')
local Entry = require('online.entry')
local Hud = require('ui.hud')
local Practice = require('matches.practice')
local Radar = require('ui.radar')
local Stage = require('view.stage')
local Water = require('view.water')
local preferences = require('systems.preferences')
local sound = require('systems.sound')
local widgets = require('ui.widgets')

-- The game offers a flight against bots once the server kept the player waiting for `patience` seconds.
local Match = {patience = 2.5}
Match.__index = Match

-- Takes the mode, the way in, `practice`, `quick`, `host`, `join` or `enter`, the invite code of a join and the check that plays the match by itself, when there is one.
function Match.new(request)
    return setmetatable({request = request, waited = 0, controls = Controls.new()}, Match)
end

function Match:enter()
    window.setBackLeavesApp(false)

    -- A gamepad does not keep the screen awake.
    window.addKeepScreenOn({owner = self})
    self.water = Water.new()
    self:mountNotice()
    if self.request.way == 'practice' then
        self.match = Practice.new(self.request.mode, preferences.profile())
    else
        -- The others fly on while the player looks away, so an online match never stands still on one device.
        self.halt = haylen.lifecycle().halt
        haylen.setLifecycle({halt = 'background'})
        self.entry = Entry.new(self.request, preferences.server(), preferences.profile(), self)
    end
end

-- The panel that shows while nobody plays: the search for the server, the invite code or what went wrong.
function Match:mountNotice()
    self.notice = ui.mount(ui.column{
        justify = 'center',
        padding = 48,
        onCancel = function()
            self:leave()
        end,
        ui.panel{
            width = 860,
            align = 'center',
            gap = 24,
            ui.label{id = 'title', text = widgets.text('match.connecting'), font = 'heading', textAlign = 'center', align = 'stretch'},
            ui.label{id = 'code', text = '', font = 'title', color = 'warningText', textAlign = 'center', align = 'stretch', visible = false, style = {fonts = {title = {font = 'lilita', size = 120}}}},
            ui.label{id = 'text', text = '', color = 'textMuted', textAlign = 'center', align = 'stretch', visible = false},
            ui.busyIndicator{id = 'busy', size = 72, align = 'center'},
            ui.column{
                width = 520,
                align = 'center',
                gap = 16,
                ui.column{id = 'instead', visible = false, align = 'stretch', widgets.button('practice', 'start.practice', function()
                    scene.replace(Match.new({mode = self.request.mode, way = 'practice'}), {duration = 0.5, color = '#FF1E1B33'})
                end, {sound = 'confirm'})},
                widgets.button('cancel', 'start.back', function()
                    self:leave()
                end, {variant = 'default', sound = 'back'}),
            },
        },
    }, {owner = self})
    self.notice.visible = false
end

function Match:update(dt)
    if self.leaving then
        return
    end

    if self.entry then
        self.entry:update()
        if self.stage and self.entry.match ~= self.match then
            self:clearStage()
        end
        self.match = self.entry.match
    end
    if self.request.check then
        self.request.check:update(dt, self.entry or self)
    end
    if self.match and not (self.entry and self.entry.failure) then
        self.match:update(dt, self:command())
    end
    self:show(dt)
end

-- Reads the devices into the command of the next steps.
function Match:command()
    if self.request.check then
        return self.request.check:command(self.match)
    end

    local slot = self.match.slot
    if not self.hud or self.hud.asking or not slot or not self.match.world.planes[slot] then
        return Command.none
    end
    if input.pressed('leave') then
        self.hud:ask(true)
        return Command.none
    end
    return self.controls:read(self.match, self.stage.view and self.stage.camera)
end

-- Shows the sky once the own plane flies there, and the notice until then.
function Match:show(dt)
    local match = self.match
    local playing = match and match.slot and match.world.planes[match.slot] and match.world.roster[match.slot] and not (self.entry and self.entry.failure)
    if playing and not self.stage then
        self.stage = Stage.new(self.match)
        self.hud = Hud.new(self, function()
            self:leave()
        end)
    end

    self.notice.visible = not playing
    if playing then
        self.stage:update(dt)
        self.hud:update(match, self.entry and self.entry:code(), dt)
        self.stage.covers = self.hud:covers()
        self.stage.covers[#self.stage.covers + 1] = Radar.cover()
        self:announce(match.world.phase)
        local own = match.world.planes[match.slot]
        sound.engine(own.fallen == 0 and own.speed or nil)
    else
        self.water:update(dt)
        self:explain(dt)
    end
end

function Match:announce(phase)
    if phase ~= self.phase then
        self.phase = phase
        if phase == 'play' and self.request.mode ~= 'arena' then
            sound.play('go')
        elseif phase == 'over' then
            sound.play('rank')
        end
    end
end

-- Tells what the player waits for. The code shows until the friend comes, and a failure stays until the player goes back.
function Match:explain(dt)
    local failure, code = self.entry.failure, self.entry:code()
    self.waited = self.waited + dt
    self.notice:set('instead', {visible = failure ~= nil or (self.request.way == 'enter' and self.waited > Match.patience)})
    local answered = self.match and (self.entry.lobby or self.match.host)
    local companion = self.entry:companion()
    local alone = code and not companion and (self.request.way == 'host' and 'invite' or self.request.way == 'quick' and 'searching')
    local state = failure or alone or answered and 'joining' or 'connecting'
    if state == self.explained then
        return
    end

    self.explained = state
    if self.hud then
        self:clearStage()
        sound.engine(nil)
    end
    self.notice:set('title', {text = widgets.text('match.' .. (failure and 'failed' or state))})
    self.notice:set('code', {visible = state == 'invite', text = code or ''})
    local text = failure and 'failure.' .. failure or alone and 'match.waiting' or 'match.here'
    self.notice:set('text', {visible = (failure or alone or companion) and true or false, text = widgets.text(text, {name = companion})})
    self.notice:set('busy', {visible = not failure})
    self.notice:command(failure and 'practice' or 'cancel', 'focus')
end

-- Closes the picture of a match that ended or that goes on as another one after a lost connection.
function Match:clearStage()
    self.hud:close()
    self.hud, self.stage = nil, nil
end

function Match:leave()
    if not self.leaving then
        self.leaving = true
        if self.entry then
            self.entry:handOver()
        end
        scene.pop({duration = 0.6, color = '#FF1E1B33'})
    end
end

function Match:exit()
    sound.engine(nil)
    if self.entry then
        self.entry:close()
        haylen.setLifecycle({halt = self.halt})
    else
        self.match:close()
    end
    input.clearVirtual()
end

function Match:render()
    if self.stage then
        self.stage:draw()
    else
        graphics2d.beginScreen()
        self.water:draw(viewport.visibleRect())
    end
end

function Match:ui()
    if self.stage and not self.hud.asking then
        Radar.draw(self.match, self.stage)
    end
end

return Match
