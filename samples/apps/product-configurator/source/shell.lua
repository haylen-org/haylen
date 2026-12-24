-- The frame of the app: the chair fills the screen as a play area that the camera turns over, a bar at the top holds the name of the chair, its price and the review of the order, and a card holds the options in a stack of their own, beside the chair on a wide window and under it on a narrow one. The frame mounts once in the scene of the app, so going to the options of a part changes only the inside of the card, and the review of the order opens over everything as a sheet. Where the device sees the room around it, the room of the person takes the place of the frame and the showroom until the person leaves it.
local events = require('haylen.events')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local system = require('haylen.system')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local xr = require('haylen.xr')

local Product = require('product')
local Room = require('room')
local Showroom = require('showroom')
local Style = require('style')

local Shell = {}

-- The scene of the app, which owns the showroom, the frame and the stack of the options.
Shell.scene = {}

-- The least change of the free part of the view, as a share of the view, that frames the chair again.
Shell.tolerance = 1.0e-4

function Shell.start()
    scene.push(Shell.scene)
end

function Shell.scene:enter()
    Shell.showroom = Showroom(self)
    Shell.gui = ui.mount(Shell.frame(), {owner = self, placement = 'screen', sharedFocus = true})
    Shell.overview = require('screens.overview')()
    Shell.stack = ui.newNavigationStack{gui = Shell.gui, id = 'options', root = Shell.overview, owner = self}
    Shell.area = {x = 0, y = 0, width = 0, height = 0}
    Shell.adaptFrame()
    -- The toasts keep to the part of the view that the chair shows in, clear of the bar and the options.
    ui.setMessageArea{gui = Shell.gui, id = 'view'}
    Shell.showTotal()

    events.on('configurationChanged', function()
        Shell.showTotal()
    end, {owner = self})
    Shell.askRoom()
end

function Shell.scene:update(dt)
    if Shell.room then
        Shell.followRoom()
        return
    end
    Shell.adaptFrame()
    Shell.frameChair()
    Shell.followWheel()
    Shell.showroom:update(dt, Shell.isSteering())
end

function Shell.scene:render()
    if Shell.room then
        Shell.room:render()
        return
    end
    Shell.showroom:render()
end

-- Offers the room of the person only where a runtime shows augmented reality or asks the person first.
function Shell.askRoom()
    haylen.spawn(function()
        local support = xr.sessionSupportAsync('immersiveAr', {owner = Shell.scene}):await()
        Shell.overview:offerRoom(support.state == 'granted' or support.state == 'prompt')
    end, {owner = Shell.scene})
end

-- Opens a session of augmented reality that needs hit tests to find the floor, and shows the room in place of the frame and the showroom once it runs, or tells why it did not open.
function Shell.openRoom()
    if Shell.opening or Shell.room then
        return
    end
    Shell.opening = true
    haylen.spawn(function()
        local session, _, failure = xr.requestSessionAsync({mode = 'immersiveAr', space = 'local', required = {'hitTest'}, optional = Room.features, owner = Shell.scene}):await()
        Shell.opening = false
        if failure then
            Shell.notify(failure.message, 'warning')
            return
        end
        Shell.room = Room(session, Shell.scene)
        Shell.gui:set('frame', {visible = false})
        Shell.showroom:setAway(true)
    end, {owner = Shell.scene})
end

-- Follows the room, and brings the frame and the showroom back once its session ended.
function Shell.followRoom()
    local room = Shell.room
    if not room:isOver() then
        room:update()
        return
    end
    room:close()
    Shell.room = nil
    Shell.gui:set('frame', {visible = true})
    Shell.gui:command('stage', 'focus')
    Shell.showroom:setAway(false)
end

-- The remote of a television never enters the stage, whose directions turn the chair and would keep it there, so it stays on the options and the bar.
function Shell.frame()
    local space = Style.space
    local isTv = system.info().deviceKind == 'tv'
    return ui.stack{id = 'frame', align = 'stretch',
        ui.playArea{id = 'stage', anchor = 'stretch', anchorTo = 'screen', focusable = not isTv, autofocus = not isTv, accessibilityLabel = 'The chair in 3D, which a drag turns around.'},
        ui.column{id = 'view', anchor = 'stretch'},
        ui.card{id = 'bar', anchor = 'stretchTop', height = Style.size.bar, margin = {space.s, space.s, 0, space.s}, padding = {0, space.m, 0, space.l},
            ui.row{gap = space.s, grow = 1, alignItems = 'center',
                ui.image{image = 'images/logo.svg', width = 40, height = 40, accessibilityHidden = true},
                ui.label{text = Product.name, font = 'heading', grow = 1, wrap = false},
                ui.label{id = 'total', text = '', font = 'heading', wrap = false},
                ui.button{id = 'review', text = 'Review', variant = 'primary', onClick = function()
                    Shell.review()
                end},
            },
        },
        ui.card{id = 'panel', padding = 0, ui.column{id = 'options', grow = 1, gap = 0, align = 'stretch'}},
    }
end

-- Puts the options beside the chair on a wide window and under it on a narrow one, with the share of the height of the safe area that `Style.compactShare` gives, and keeps the node "view" on the part of the screen that the bar and the options leave to the chair.
function Shell.adaptFrame()
    local _, unit = ui.scale()
    local safe = viewport.safeRect()
    local wide = safe.width / unit >= Style.wideWidth
    local height = wide and 0 or math.floor(safe.height / unit * Style.compactShare)
    if wide == Shell.wide and height == Shell.panelHeight then
        return
    end
    Shell.wide = wide
    Shell.panelHeight = height

    local space = Style.space
    local top = Style.size.bar + space.s * 2
    if wide then
        Shell.gui:set('panel', {anchor = 'stretchRight', width = Style.size.panel, height = 'auto', margin = {top, space.s, space.s, 0}})
        Shell.gui:set('view', {margin = {top, Style.size.panel + space.s * 2, space.s, space.s}})
        return
    end
    Shell.gui:set('panel', {anchor = 'stretchBottom', width = 'auto', height = height, margin = {0, space.s, space.s, space.s}})
    Shell.gui:set('view', {margin = {top, space.s, height + space.s * 2, space.s}})
end

-- Frames the chair again whenever the part of the view that the bar and the options leave changes, such as when the window resizes or a phone turns. The node "view" lies where the last frame drew it, so its part of the window comes from the window of that frame, and the frame after a resize frames the chair in the new layout.
function Shell.frameChair()
    local visible = viewport.visibleRect()
    local drawn = Shell.drawn or visible
    Shell.drawn = visible
    local view = Shell.gui:bounds('view')
    if not view or view.width <= 0 or view.height <= 0 then
        return
    end

    local aspect = visible.width / visible.height
    local x = (view.x - drawn.x) / drawn.width
    local y = (view.y - drawn.y) / drawn.height
    local width = view.width / drawn.width
    local height = view.height / drawn.height
    local area = Shell.area
    local same = math.abs(area.x - x) < Shell.tolerance and math.abs(area.y - y) < Shell.tolerance and math.abs(area.width - width) < Shell.tolerance and math.abs(area.height - height) < Shell.tolerance
    if same and Shell.aspect == aspect then
        return
    end

    area.x, area.y, area.width, area.height = x, y, width, height
    Shell.aspect = aspect
    Shell.showroom:frame(area, aspect)
end

-- A wheel over the chair gives the stage the focus, so the camera comes closer even while a control of the options held the focus.
function Shell.followWheel()
    if not input.mouseInside() or ui.usingPointer() then
        return
    end
    local scrollX, scrollY = input.mouseScroll()
    if scrollX == 0 and scrollY == 0 then
        return
    end
    Shell.gui:command('stage', 'focus')
end

-- Whether the camera reads the devices: while the stage or nothing holds the focus, so the arrows and the sticks never move the camera while they move between the options.
function Shell.isSteering()
    local focus = ui.focused()
    return focus == nil or focus.id == 'stage'
end

function Shell.showTotal()
    Shell.gui:set('total', {text = Product.money(Product.total())})
end

-- Confirms what the person just did in a toast under the chair.
function Shell.notify(text, tone)
    ui.showMessage{text = text, tone = tone or 'neutral', indicator = 'icon', owner = Shell.scene}
end

-- Opens the review of the order as a sheet as tall as it measures, which tells once the chair went to the cart.
function Shell.review()
    if Shell.reviewSheet and not Shell.reviewSheet.dismissed then
        return
    end
    Shell.reviewSheet = ui.present(require('screens.review')(), {detents = {'fit'}, owner = Shell.scene, onDismiss = function(event)
        if event.result == 'cart' then
            Shell.notify('The ' .. Product.name .. ' is in your cart, at ' .. Product.money(Product.total()) .. '.', 'success')
        end
    end})
end

-- Opens the sheet that writes the chair with its choices into a 3D file.
function Shell.save()
    if Shell.saveSheet and not Shell.saveSheet.dismissed then
        return
    end
    Shell.saveScreen = require('screens.save')()
    Shell.saveSheet = ui.present(Shell.saveScreen, {detents = {'fit'}, owner = Shell.scene})
end

-- Asks before the choices go back to the chair as it comes.
function Shell.confirmReset()
    Shell.resetAlert = ui.presentAlert{title = 'Start over?', message = 'The chair goes back to its fabric, legs and arms as it comes.', owner = Shell.scene,
        actions = {{id = 'keep', text = 'Keep my choices', role = 'cancel'}, {id = 'reset', text = 'Start over', role = 'destructive'}},
        onDismiss = function(event)
            if event.result == 'reset' then
                Product.reset()
                Shell.notify('The chair is as it comes.')
            end
        end}
end

return Shell
