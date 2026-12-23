-- The guide of a visit in a headset or in the room of the person: a board on the other side of the piece with the way to every piece, how the person turns and whether they sit, and the way out, since nothing of the screen shows in a headset. It stands beside the piece that the person visits.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Board = require('board')
local Collection = require('collection')
local Style = require('style')

local Guide = haylen.class('Guide', Board)

-- The size of the guide in units of the UI.
Guide.size = {width = 400, height = 584}

-- The table `actions` holds what the board does: `go` with a piece, `setTurning` with "snap" or "smooth", `setSeated` with whether the person sits, and `leave`.
function Guide:init(world, owner, actions)
    Guide.super.init(self, world, Guide.size.width, Guide.size.height, owner)
    local rows = {ui.row{gap = Style.space.s,
        ui.image{image = 'images/logo.svg', width = 48, height = 48, accessibilityHidden = true},
        ui.label{text = 'The gallery', font = 'title', wrap = false},
    }}
    for _, piece in ipairs(Collection.pieces) do
        rows[#rows + 1] = ui.button{id = piece.id, text = piece.name, onClick = function() actions.go(piece) end}
    end
    rows[#rows + 1] = ui.segmentedControl{id = 'turning', items = {{id = 'snap', text = 'Turn in steps'}, {id = 'smooth', text = 'Turn smoothly'}}, selected = 'snap', accessibilityLabel = 'Turning', onChange = function(event) actions.setTurning(event.value) end}
    rows[#rows + 1] = ui.toggle{id = 'seated', text = 'I am sitting', onChange = function(event) actions.setSeated(event.checked) end}
    rows[#rows + 1] = ui.spacer{grow = 1}
    rows[#rows + 1] = ui.button{id = 'leave', text = 'Leave the visit', variant = 'primary', onClick = function() actions.leave() end}
    self:mount(rows)
end

-- Marks the piece that the person visits, and shows how to turn and sit only where the person moves through the hall, since the room of the person moves with them.
function Guide:refresh(current, moves)
    for _, piece in ipairs(Collection.pieces) do
        self.gui:set(piece.id, {checked = piece == current})
    end
    self.gui:set('turning', {visible = moves})
    self.gui:set('seated', {visible = moves})
end

return Guide
