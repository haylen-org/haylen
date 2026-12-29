-- Selection outlines: three pawns of a board, one in front of a stone wall, one half behind it and one that walks behind it, whose outlines mark the ones that the person picks. The line has one color where a pawn is in sight and another where the wall hides it, a glow that fades out past the line and a pulse. A tap picks one pawn, and the control picks every pawn again. The code card shows the outline with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local SelectionOutlines = haylen.class('SelectionOutlines', Stage3D)

SelectionOutlines.bounds = m.box3d({-1.25, 0, -0.75}, {1.25, 0.95, 0.75})
SelectionOutlines.yaw = math.rad(-12)
SelectionOutlines.pitch = math.rad(14)

SelectionOutlines.names = {'Front pawn', 'Middle pawn', 'Walking pawn'}
SelectionOutlines.picks = {{id = '0', text = 'Every pawn'}, {id = '1', text = 'Front pawn'}, {id = '2', text = 'Middle pawn'}, {id = '3', text = 'Walking pawn'}}
SelectionOutlines.pulses = {{id = '0', text = 'Still'}, {id = '0.5', text = 'Every 2 seconds'}, {id = '1', text = 'Every second'}}

-- The color of the line in sight and behind the wall, and the way and the seconds of the pawn that walks.
SelectionOutlines.seen = '#FF7FE0FF'
SelectionOutlines.hidden = '#FFFF5A4A'
SelectionOutlines.walk = 0.95
SelectionOutlines.walkSeconds = 8

function SelectionOutlines:enter()
    self.picked = 0
    self.width = 3
    self.glow = 10
    self.pulse = 0.5
    self.time = 0
    self:look({bounds = SelectionOutlines.bounds, yaw = SelectionOutlines.yaw, pitch = SelectionOutlines.pitch})
    self:ground()

    local primitives = graphics3d.primitives
    local world = self:renderWorld()
    local profile = {m.vec2(0, 0), m.vec2(0.17, 0), m.vec2(0.18, 0.04), m.vec2(0.16, 0.09), m.vec2(0.09, 0.15), m.vec2(0.065, 0.3), m.vec2(0.075, 0.38), m.vec2(0.12, 0.41)}
    for index = 0, 12 do
        local turn = -math.pi / 3 + index / 12 * (math.pi / 2 + math.pi / 3)
        profile[#profile + 1] = m.vec2(math.max(math.cos(turn) * 0.13, 0), 0.55 + math.sin(turn) * 0.13)
    end
    local pawn = graphics3d.newMesh(primitives.lathe(profile, {segments = 48}), {pickable = true})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.3, 0.6, 0.16), radius = 0.03, segments = 4})), materials = {self:material('stone')}, transform = m.compose({0.35, 0.3, 0})})
    self.pawns = {
        world:add({mesh = pawn, materials = {self:material('body')}, transform = m.compose({-0.75, 0, 0.45})}),
        world:add({mesh = pawn, materials = {self:material('good')}, transform = m.compose({-0.32, 0, -0.32})}),
        world:add({mesh = pawn, materials = {self:material('soft')}, transform = m.compose({0.35, 0, -0.5})}),
    }
    self:apply()

    self:legend({{SelectionOutlines.seen, 'In sight'}, {SelectionOutlines.hidden, 'Behind the wall'}})
    self:frame({
        act = 'Mark a pawn alone',
        hint = 'The line keeps its width on the screen at every distance, and its part behind the wall takes a color of its own.',
        controls = {
            ui.formField{label = 'Marked', ui.stepper{id = 'picked', items = SelectionOutlines.picks, selected = '0', wrap = true, onChange = function(event) self:change('picked', tonumber(event.selected)) end}},
            ui.formField{label = 'Width', ui.slider{id = 'width', min = 1, max = 8, step = 1, value = self.width, showValue = true, onChange = function(event) self:change('width', event.value) end}},
            ui.formField{label = 'Glow', ui.slider{id = 'glow', min = 0, max = 32, step = 2, value = self.glow, showValue = true, onChange = function(event) self:change('glow', event.value) end}},
            ui.formField{label = 'Pulse', ui.stepper{id = 'pulse', items = SelectionOutlines.pulses, selected = '0.5', wrap = true, onChange = function(event) self:change('pulse', tonumber(event.selected)) end}},
        },
    })
end

function SelectionOutlines:change(key, value)
    self[key] = value
    self:apply()
end

-- Marks the pawns that the person picked and shows their outline in the card.
function SelectionOutlines:apply()
    for index, pawn in ipairs(self.pawns) do
        local marked = self.picked == 0 or self.picked == index
        pawn.outline = marked and {color = SelectionOutlines.seen, width = self.width, hiddenColor = SelectionOutlines.hidden, hiddenOpacity = 0.8, glow = self.glow, pulse = self.pulse} or nil
    end
    self:setCode(string.format([[
pawn.outline = {color = '%s', width = %d, hiddenColor = '%s', hiddenOpacity = 0.8,
    glow = %d, pulse = %g}]], SelectionOutlines.seen, self.width, SelectionOutlines.hidden, self.glow, self.pulse))
end

function SelectionOutlines:act(ray)
    local hit = self:renderWorld():raycast(ray)
    for index, pawn in ipairs(self.pawns) do
        if hit and hit.instance == pawn then
            self:change('picked', index)
            self:set('picked', {selected = tostring(index)})
        end
    end
end

function SelectionOutlines:update(dt)
    SelectionOutlines.super.update(self, dt)
    self.time = self.time + dt
    local x = 0.1 + math.sin(self.time / SelectionOutlines.walkSeconds * 2 * math.pi) * SelectionOutlines.walk
    self.pawns[3].transform = m.compose({x, 0, -0.5})
    self:status(string.format('%s marked, line of %d points with a glow of %d', self.picked == 0 and 'Every pawn' or SelectionOutlines.names[self.picked], self.width, self.glow))
end

return SelectionOutlines
