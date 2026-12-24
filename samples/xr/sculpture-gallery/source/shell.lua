-- The frame of the app: the hall fills the screen as a play area that the camera looks through, and a bar at the bottom names the piece beside the person, goes to the one before and the one after, changes its finish and its motion, and holds the ways into a headset and into the room of the person where the device has them. The walk on the screen and the visit in a session share one gallery, so a piece keeps its finish wherever the person changed it.
local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')
local system = require('haylen.system')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local Collection = require('collection')
local Gallery = require('gallery')
local Style = require('style')
local Visit = require('visit')
local Walk = require('walk')

local Shell = {}

-- The scene of the app, which owns the gallery, the bar and everything that they start.
Shell.scene = {}

function Shell.start()
    Visit.defineActions()
    scene.push(Shell.scene)
end

function Shell.scene:load()
    Shell.gallery = Gallery(self)
    Shell.gallery:prepare(self)
end

function Shell.scene:enter()
    Shell.piece = Collection.pieces[2]
    Shell.walk = Walk(Shell.gallery, Shell.piece)
    Shell.visit = Visit(Shell.gallery, self, Shell.go)
    Shell.gui = ui.mount(Shell.frame(), {owner = self, placement = 'screen', sharedFocus = true})
    Shell.showPiece()
    events.on('pieceChanged', function()
        Shell.showPiece()
    end, {owner = self})
    Shell.offer('vr', 'immersiveVr')
    Shell.offer('ar', 'immersiveAr')
end

-- The bar takes the focus on a television, whose remote reaches everything from it and never enters the hall, whose directions would keep it there.
function Shell.frame()
    local space = Style.space
    local isTv = system.info().deviceKind == 'tv'
    return ui.stack{align = 'stretch',
        ui.playArea{id = 'hall', anchor = 'stretch', anchorTo = 'screen', focusable = not isTv, autofocus = not isTv, accessibilityLabel = 'The hall in 3D. A drag looks around, and a tap on the floor walks there.'},
        ui.row{anchor = 'stretchBottom', margin = space.s, justify = 'center',
            ui.card{id = 'bar', grow = 1, maxWidth = 620, padding = space.m, gap = space.s,
                ui.row{gap = space.s,
                    ui.button{id = 'previous', text = 'Previous', onClick = function() Shell.go(Collection.neighbor(Shell.piece, -1)) end},
                    ui.label{id = 'name', text = '', font = 'heading', textAlign = 'center', grow = 1, wrap = false},
                    ui.button{id = 'next', text = 'Next', autofocus = isTv, onClick = function() Shell.go(Collection.neighbor(Shell.piece, 1)) end},
                },
                ui.row{gap = space.s, justify = 'center', wrap = true, lineGap = space.s,
                    ui.button{id = 'finish', text = '', onClick = function() Collection.pickNext(Shell.piece) end},
                    ui.button{id = 'motion', text = '', onClick = function() Collection.toggle(Shell.piece) end},
                    Shell.wayIn('vr', 'immersiveVr', 'Enter the hall in VR'),
                    Shell.wayIn('ar', 'immersiveAr', 'View in your room'),
                },
            },
        },
    }
end

function Shell.wayIn(id, mode, text)
    return ui.xrButton{id = id, mode = mode, space = 'localFloor', optional = Visit.features, text = text, exitText = 'Leave the visit', variant = 'primary', visible = false, onFail = function(event)
        ui.showMessage{text = event.message, tone = 'warning', indicator = 'icon', owner = Shell.scene}
    end}
end

-- Shows the way into a mode only where a runtime opens it or asks the person first.
function Shell.offer(id, mode)
    haylen.spawn(function()
        local support = xr.sessionSupportAsync(mode, {owner = Shell.scene}):await()
        Shell.gui:set(id, {visible = support.state == 'granted' or support.state == 'prompt'})
    end, {owner = Shell.scene})
end

-- Goes to the piece, in the session while the person visits in one and on the screen otherwise.
function Shell.go(piece)
    if Shell.visiting then
        Shell.visit:go(piece)
    else
        Shell.walk:go(piece)
    end
end

-- Follows the piece beside the person, which the bar acts on.
function Shell.followPiece()
    local piece
    if Shell.visiting then
        piece = Shell.visit.piece
    else
        piece = Shell.gallery:nearest(Shell.walk.motion and Shell.walk.motion.to or Shell.walk.place)
    end
    if piece ~= Shell.piece then
        Shell.piece = piece
        Shell.showPiece()
    end
end

function Shell.showPiece()
    local piece = Shell.piece
    Shell.gui:set('name', {text = piece.name})
    Shell.gui:set('finish', {text = 'Finish: ' .. Collection.finish(piece).name})
    Shell.gui:set('motion', {text = Collection.isMoving(piece) and 'Stop it' or 'Move it'})
end

-- A session opens from the bar and ends from the bar, the guide, the headset or the system, so the shell follows the sessions of the app.
function Shell.followSession()
    local session = xr.sessions()[1]
    if session and not Shell.visiting then
        Shell.visiting = true
        Shell.visit:begin(session, Shell.piece)
    elseif Shell.visiting and Shell.visit:isOver() then
        Shell.visiting = false
        Shell.visit:finish()
        Shell.walk:resume(Gallery.standing(Shell.visit.piece))
    end
end

function Shell.isOnBar(x, y)
    local bar = Shell.gui:bounds('bar')
    return bar ~= nil and x >= bar.x and x <= bar.x + bar.width and y >= bar.y and y <= bar.y + bar.height
end

-- Whether the camera reads the devices: while the hall or nothing holds the focus, so the arrows and the sticks never walk while they move through the bar.
function Shell.isSteering()
    local focus = ui.focused()
    return focus == nil or focus.id == 'hall'
end

function Shell.scene:update(dt)
    Shell.followSession()
    if Shell.visiting then
        Shell.visit:update(dt)
    else
        Shell.walk:update(dt, Shell.isSteering())
        Shell.walk:followTaps(Shell.isOnBar)
    end
    Shell.followPiece()
    Shell.gallery:update(dt)
end

-- The window of a computer shows what the person in the headset sees, while the runtime of the development runs draws the eyes into the window itself.
function Shell.scene:render()
    if Shell.visiting and Shell.visit.started then
        Shell.visit:render(Shell.visit.session.runtime == 'openXr' and haylen.platform ~= 'android')
        return
    end
    Shell.walk:render()
end

return Shell
