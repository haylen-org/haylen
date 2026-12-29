-- The scene of the cove. It owns the cove for the whole life of the game and shows it in three modes: the title over a slow drift of the camera, the voyage itself and the ending.
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local window = require('haylen.window')

local Ambience = require('systems.ambience')
local Cove = require('systems.cove')
local Ending = require('ui.ending')
local Hud = require('ui.hud')
local Pause = require('scenes.pause')
local Title = require('ui.title')
local markers = require('ui.markers')
local preferences = require('systems.preferences')
local sound = require('systems.sound')

local Voyage = haylen.class('Voyage')

-- The seconds in which the picture darkens and clears between two modes.
Voyage.fadeTime = 0.4

-- The intent behind the title and the ending, where nobody plays and only the sea and what floats on it move.
Voyage.still = {direction = m.vec3(0, 0, 0), throttle = 0, rudder = 0, jump = false}

function Voyage:init(launch)
    self.launch = launch
    self.cover = 0
    self.walk = m.vec2(0, 0)
    self.selecting = false
end

function Voyage:load(context)
    context:preloadAsync('voyage'):await()
    self.cove = Cove(scene.world(self))
    self.cove:loadAsync(self, function(share) context:progress(share) end)
end

function Voyage:enter()
    self.ambience = Ambience()
    self.cove.onNotice = function(key, arguments) self:notice(key, arguments) end
    if self.launch.play then
        self:play()
        self:openMoment()
    else
        self:showTitle()
    end

    -- The engine only stops time while the app is away, so the pause menu keeps the voyage paused for the player who comes back.
    events.on('appBackground', function() self:openPause() end, {owner = self})
    events.on('appInactive', function()
        if haylen.lifecycle().halt == 'inactive' then
            self:openPause()
        end
    end, {owner = self})
end

function Voyage:exit()
    self.screen:close()
    self.ambience:stop()
    self.cove:silence()
    self.cove.view:grab(false)
end

-- Puts the voyage at the moment that the launch arguments name.
function Voyage:openMoment()
    local launch, cove = self.launch, self.cove
    if launch.phase then
        cove.cycle:begin(launch.phase)
    end
    if launch.place then
        cove.player:wakeAt(launch.place.x, launch.place.z)
        cove.view:startBehind()
    end
end

function Voyage:showScreen(mode, screen)
    if self.screen then
        self.screen:close()
    end
    self.mode = mode
    self.screen = screen
    self.cove.view:grab(mode == 'play')
    self:keepScreenOn(mode == 'play')
    self.cove.sky:setInVoyage(mode == 'play')
end

-- Keeps the screen on while the player plays, since a gamepad does not keep it awake, and leaves it to the system in the menus.
function Voyage:keepScreenOn(playing)
    if self.screenOn then
        self.screenOn:disconnect()
    end
    self.screenOn = playing and window.addKeepScreenOn({owner = self}) or nil
end

function Voyage:showTitle()
    self.cove:restart()
    self.cove.cycle:begin('dusk')
    self.cove.cycle.time = self.cove.cycle:secondsLeft() * 0.5
    self:showScreen('title', Title(self))
    sound.music('day')
end

function Voyage:play()
    self.cove:restart()
    self.cove.view:startBehind()
    self:showScreen('play', Hud(self.cove, function() self:openPause() end))
    self:notice('start')
end

function Voyage:finish()
    sound.play('ending')
    self:showScreen('ending', Ending(self, self.cove.cycle.day))
end

-- Darkens the picture, calls the method that changes the mode and clears the picture again.
function Voyage:change(method)
    self.next = self.next or method
end

function Voyage:updateCover(dt)
    self.cover = m.moveToward(self.cover, self.next and 1 or 0, dt / Voyage.fadeTime)
    if self.next and self.cover >= 1 then
        local method = self.next
        self.next = nil
        method(self)
    end
end

function Voyage:notice(key, arguments)
    if self.mode == 'play' then
        self.screen:notice(key, arguments)
    end
end

function Voyage:openPause()
    if self.mode == 'play' and not self.next and not self.cove.won and scene.top() == self and not scene.transitioning() then
        scene.push(Pause(self))
    end
end

function Voyage:covered()
    self.screen:setVisible(false)
    self.cove.view:grab(false)
    self:keepScreenOn(false)
    input.clearVirtual()
end

function Voyage:uncovered()
    self.screen:setVisible(true)
    self.cove.view:grab(self.mode == 'play')
    self:keepScreenOn(self.mode == 'play')
    local rich = preferences.get('detail') == 'rich'
    if rich ~= self.cove.rich then
        self.cove:setDetail(rich)
    end
end

-- Reads where the player goes: along the ground as the camera looks, and ahead or astern with the rudder in the boat. The select button of a remote, which is Enter, acts while a prompt shows and jumps otherwise.
function Voyage:readIntent()
    local x, y = input.vector('move')
    local right, ahead = self.cove.view:ground()
    local throttle = math.abs(y) > 0.2 and -y or math.abs(x) * 0.5
    local acts = self.selecting or self.cove.prompt ~= nil and input.down('select')
    self.walk = m.vec2(x, y)
    return {direction = right * x - ahead * y, throttle = throttle, rudder = x, jump = not acts and (input.stepPressed('jump') or input.stepPressed('select'))}
end

function Voyage:fixedUpdate(step)
    self.cove:step(step, self.mode == 'play' and self:readIntent() or Voyage.still)
end

function Voyage:update(dt)
    self:updateCover(dt)
    if self.mode ~= 'play' then
        return
    end
    if input.pressed('pause') then
        self:openPause()
        return
    end

    local selects = self.cove.prompt ~= nil and input.pressed('select')
    self.selecting = selects or self.selecting and input.down('select')
    self.cove:update(dt, {act = input.pressed('act') or selects, strike = input.pressed('strike')})
    self.screen:update()
    if self.cove.triumph >= Cove.triumphTime then
        self:change(self.finish)
    end
end

function Voyage:lateUpdate(dt)
    if self.mode == 'play' then
        self.cove.view:update(dt, self.walk)
        self.cove:show(dt)
        self:listen()
    else
        self:drift(dt)
    end
end

-- Moves the cove behind the title and the ending.
function Voyage:drift(dt)
    self.cove:move(dt)
    self.cove.view:drift(dt)
    self.cove:show(dt)
    self:listen()
end

function Voyage:listen()
    self.cove.view:listen(self.cove.player.position)
    self.ambience:update(self.cove.player.position, self.cove:darkness())
end

function Voyage:render()
    self.cove:render()
    if self.mode == 'play' and not self.cove.won then
        markers.draw(self.cove)
    end
    self:drawCover()
end

-- Darkens the picture between the modes, during a faint and under the pause menu.
function Voyage:drawCover()
    local cover = math.max(self.cover, self.mode == 'play' and self.cove:veil() or 0, haylen.paused() and 0.45 or 0)
    if cover > 0 then
        graphics2d.beginScreen()
        graphics2d.drawRect(graphics2d.canvasBounds(), m.color('#FF1E1B33'):withAlpha(cover))
    end
end

return Voyage
