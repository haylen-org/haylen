-- The wooden sign beside the island in a headset, since nothing of the screen shows there: who lives here, how the person turns and whether they sit, and the way out. A ray, a finger and a pinch press its GUI.
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Hud = require('ui.hud')
local Residents = require('life.residents')
local Style = require('style')
local config = require('config')

local Sign = haylen.class('Sign')

-- The units of the UI in one meter, which make a button five centimeters tall for a hand within reach, and the size of the sign in those units.
Sign.unitsPerMeter = 1100
Sign.size = {width = 380, height = 456}

-- Where the foot of the sign stands on the table, which way it looks and how far it leans back.
Sign.place = m.vec3(-0.545, config.stand.table, 0.06)
Sign.turn = 0.6
Sign.lean = -0.22

-- How far the board reaches past the panel on each side, how thick it is and how far the panel lies before it, in meters.
Sign.board = {border = 0.014, depth = 0.014, gap = 0.003}

-- The table `actions` holds the kinds that live here already in `met` and what the sign does: `setTurning` with "snap" or "smooth", `setSeated` with whether the person sits, `move`, which lets the person put the island down again, and `leave`.
function Sign:init(world, owner, actions)
    local units = Sign.unitsPerMeter
    local size, board = m.vec2(Sign.size.width / units, Sign.size.height / units), Sign.board
    local wood = graphics3d.newMaterial({baseColor = '#FF8A5C3C', roughness = 0.6})
    local slab = graphics3d.primitives.roundedBox({size = m.vec3(size.x + board.border * 2, size.y + board.border * 2, board.depth), radius = board.depth / 2 - 0.0005})
    local rotation = m.fromAxisAngle(m.up(), Sign.turn) * m.fromAxisAngle(m.right(), Sign.lean)
    local middle = Sign.place + rotation:rotate(m.vec3(0, size.y / 2 + board.border, 0))
    self.slab = world:add({mesh = graphics3d.newMesh(slab, {pickable = true}), materials = {wood}, transform = m.compose(middle - rotation:rotate(m.vec3(0, 0, board.gap + board.depth / 2)), rotation)})
    self.panel = world:addGuiPanel({size = size, unitsPerMeter = units, transform = m.compose(middle, rotation), owner = owner})
    self.gui = ui.mount(self:frame(actions), {surface = self.panel.surface, placement = 'screen', owner = owner})
    for name in pairs(actions.met) do
        self:show(name)
    end
    self:setShown(false)
    events.on('residentMet', function(event) self:show(event.name) end, {owner = owner})
end

-- Shows the picture of a kind that lives here in its full colors.
function Sign:show(name)
    self.gui:set('face-' .. name, {style = {opacity = 1}, accessibilityLabel = Hud.greetings[name]})
end

function Sign:frame(actions)
    local faces = {}
    for _, name in ipairs(Residents.names) do
        faces[#faces + 1] = ui.image{id = 'face-' .. name, image = 'ui/' .. name .. '.png', width = 48, height = 48, style = {opacity = 0.35}, accessibilityLabel = Hud.wishes[name]}
    end
    return ui.card{width = Sign.size.width, height = Sign.size.height, padding = Style.space.m, gap = Style.space.s, onCancel = function() self.panel.surface.focused = false end,
        ui.label{text = 'Who lives here', font = 'heading', wrap = false},
        ui.row{justify = 'spaceBetween', children = faces},
        ui.label{text = 'Lift the land, hold the cloud, move the sun and take a seed.', color = 'textMuted', grow = 1},
        ui.segmentedControl{id = 'turning', items = {{id = 'snap', text = 'Turn in steps'}, {id = 'smooth', text = 'Smoothly'}}, selected = 'snap', accessibilityLabel = 'Turning', onChange = function(event) actions.setTurning(event.selected) end},
        ui.toggle{id = 'seated', text = 'I am sitting', onChange = function(event) actions.setSeated(event.checked) end},
        ui.button{id = 'move', text = 'Move the island', onClick = function() actions.move() end},
        ui.button{id = 'leave', text = 'Leave', variant = 'primary', onClick = function() actions.leave() end},
    }
end

-- Shows how to turn and sit only on the terrace, and the way to put the island down again only in the room of the person.
function Sign:setInRoom(inRoom)
    self.gui:set('turning', {visible = not inRoom})
    self.gui:set('seated', {visible = not inRoom})
    self.gui:set('move', {visible = inRoom})
end

function Sign:setShown(shown)
    self.panel.visible = shown
    self.slab.visible = shown
end

return Sign
