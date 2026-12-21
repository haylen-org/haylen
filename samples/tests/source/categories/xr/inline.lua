-- Sessions and the inline runtime: the answer of the runtimes for every mode of XR, an inline session that the buttons open and close, the states it goes through, and its one view seen from above with the field of view that the runtime "inline" gives it in this frame.
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local Test = require('harness.test')

local Inline = haylen.class('Inline', Test)

Inline.code = [[
local support = xr.sessionSupportAsync('immersiveVr'):await()
local session = xr.requestSessionAsync({mode = 'inline', owner = self}):await()
local view = session.views[1]  -- The pose and the field of view of this frame.
events.on('xrSessionStateChanged', function(changed) print(changed.state) end, {owner = self})
session:close()]]

Inline.modes = {'inline', 'immersiveVr', 'immersiveAr'}
Inline.lineCount = 6

function Inline:enter()
    self.answers = {}
    self.lines = {}
    self:frame{
        hint = 'Open an inline session, then close it. A headset or a phone with AR answers "granted" or "prompt" for its immersive modes once a runtime of the platform or of a plugin runs them.',
        focus = 'open',
        code = Inline.code,
        controls = {
            ui.button{id = 'open', text = 'Open an inline session', variant = 'primary', onClick = function() self:open() end},
            ui.button{id = 'close', text = 'Close the session', onClick = function() self:close() end},
            ui.label{id = 'answer', text = '', color = 'textMuted', font = 'caption'},
            ui.sectionTitle{text = 'States'},
            ui.label{id = 'states', text = 'No session yet.', color = 'textMuted', font = 'caption'},
        },
    }
    events.on('xrSessionStateChanged', function(changed)
        table.insert(self.lines, 1, string.format('The %s session is "%s" at %.1f seconds.', changed.mode, changed.state, haylen.elapsed()))
        self.lines[Inline.lineCount + 1] = nil
        self:set('states', {text = table.concat(self.lines, '\n')})
    end, {owner = self})
    for _, mode in ipairs(Inline.modes) do
        haylen.spawn(function()
            local answer = xr.sessionSupportAsync(mode, {owner = self}):await()
            self.answers[mode] = answer
        end, {owner = self})
    end
end

function Inline:open()
    if self.session and self.session.state ~= 'ended' then
        self:set('answer', {text = 'The session is open already.'})
        return
    end
    haylen.spawn(function()
        local session, message = xr.requestSessionAsync({mode = 'inline', owner = self}):await()
        self.session = session
        self:set('answer', {text = message or ('The session runs on the runtime "' .. session.runtime .. '".')})
    end, {owner = self})
end

function Inline:close()
    if not self.session or self.session.state == 'ended' then
        self:set('answer', {text = 'No session is open.'})
        return
    end
    self.session:close()
end

-- The cards of the modes stand on top, and under them the viewer seen from above with the wedge of the field of view of its one view, as wide as the window is.
function Inline:draw(area)
    local margin = 40
    local cardWidth = (area.width - margin * 4) / 3
    for index, mode in ipairs(Inline.modes) do
        local x = margin + (index - 1) * (cardWidth + margin)
        local answer = self.answers[mode]
        local granted = answer and (answer.state == 'granted' or answer.state == 'prompt')
        graphics2d.drawRect({x, margin, cardWidth, 110}, Test.surface)
        graphics2d.drawRectOutline({x, margin, cardWidth, 110}, 2, granted and Test.green or Test.line)
        Test.caption(mode, x + 16, margin + 14, {size = 24, color = Test.ink, maxWidth = cardWidth - 32})
        Test.caption(answer and ('"' .. answer.state .. '"') or 'Asking the runtimes.', x + 16, margin + 50, {color = granted and Test.green or Test.muted, maxWidth = cardWidth - 32})
    end

    local session = self.session
    local view = session and session.views[1]
    local eyeX, eyeY = area.width / 2, area.height - margin * 2
    graphics2d.drawShape({eyeX - 14, eyeY - 14, 28, 28}, {kind = 'ellipse', color = Test.accent})
    if not view then
        Test.caption('The view of a running session draws here.', eyeX, eyeY - 60, {color = Test.muted, anchor = {0.5, 0}})
        return
    end

    local reach = math.min(eyeY - margin * 2 - 110, area.width / 2 - margin)
    for _, angle in ipairs({view.fov.left, view.fov.right}) do
        graphics2d.drawLine(eyeX, eyeY, eyeX + math.sin(angle) * reach, eyeY - math.cos(angle) * reach, 3, Test.accent)
    end
    local degrees = math.deg(view.fov.right - view.fov.left)
    Test.caption(string.format('%.0f degrees across, %d by %d pixels', degrees, view.width, view.height), eyeX, eyeY - reach - 34, {color = Test.ink, anchor = {0.5, 0}})
end

function Inline:update(dt)
    Inline.super.update(self, dt)
    local session = self.session
    if not session then
        self:status('No session of XR is open.')
        return
    end
    self:status(string.format('The %s session is "%s", shown %s, at %.2f seconds of its runtime.', session.mode, session.state, tostring(session.shown), session.displayTime))
end

return Inline
