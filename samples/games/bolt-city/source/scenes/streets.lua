-- The scene of the city. It owns the city for one saved game and shows it in three modes: the title over the roofs, the game itself and the ending.
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local window = require('haylen.window')

local Ambience = require('systems.ambience')
local Boot = require('scenes.boot')
local City = require('systems.city')
local Ending = require('ui.ending')
local Hud = require('ui.hud')
local Map = require('scenes.map')
local Pause = require('scenes.pause')
local Saves = require('systems.saves')
local Title = require('ui.title')
local markers = require('ui.markers')
local preferences = require('systems.preferences')
local sound = require('systems.sound')

local Streets = haylen.class('Streets')

-- The seconds in which the picture darkens and clears between two modes.
Streets.fadeTime = 0.4

-- The meters around the middle of the car and of the mechanic that no crown hides.
Streets.carRoom = 1.8
Streets.footRoom = 0.4

-- Takes the moment that the launch arguments name. The option `fresh` starts a new game instead of the saved one.
function Streets:init(launch, fresh)
    self.launch = launch
    self.fresh = fresh
    self.cover = 0
    self.walk = m.vec2(0, 0)
    self.selecting = false
    self.trigger = false
end

function Streets:load(context)
    context:preloadAsync('city'):await()
    local place = self.launch.place
    local saved = not (self.fresh or place) and Saves.read() or nil
    local city = City(scene.world(self), saved, self, place)
    city:loadAsync(function(share) context:progress(share) end)
    self.city = city
end

function Streets:enter()
    self.ambience = Ambience(self.city)
    self.city.onNotice = function(key) self:notice(key) end
    sound.startMusic()
    if self.launch.play or self.fresh then
        self:play()
        self:openMoment()
    else
        self:showTitle()
    end

    -- The engine only stops time while the app is away, so the pause menu keeps the game paused for the player who comes back.
    events.on('appBackground', function() self:openPause() end, {owner = self})
    events.on('appInactive', function()
        if haylen.lifecycle().halt == 'inactive' then
            self:openPause()
        end
    end, {owner = self})
end

function Streets:exit()
    self.screen:close()
    self.ambience:stop()
    self.city.view:grab(false)
end

function Streets:unload()
    if self.city then
        self.city:unload()
    end
end

-- Puts the game at the moment that the launch arguments name.
function Streets:openMoment()
    local launch, city = self.launch, self.city
    if launch.hour then
        city.clock.hour = launch.hour
    end
    if launch.storm then
        city.weather.storm = 1
        city.weather:hold(true)
    end
    if launch.drive then
        city:board(city.van)
        city.view:startBehind()
    end
end

function Streets:showScreen(mode, screen)
    if self.screen then
        self.screen:close()
    end
    self.mode = mode
    self.screen = screen
    self.city.view:grab(mode == 'play')
    self:keepScreenOn(mode == 'play')
    self.city.view:startDrift()
    self.city.sky:setInStreets(mode == 'play')
    if mode ~= 'play' then
        self.city.crowns:restoreAll()
    end
end

-- Keeps the screen on while the player plays, since a gamepad does not keep it awake, and leaves it to the system in the menus.
function Streets:keepScreenOn(playing)
    if self.screenOn then
        self.screenOn:disconnect()
    end
    self.screenOn = playing and window.addKeepScreenOn({owner = self}) or nil
end

function Streets:showTitle()
    if self.city.player.car then
        self.city:leaveCar()
    end
    self:showScreen('title', Title(self))
end

function Streets:play()
    self.city.view:startBehind()
    self:showScreen('play', Hud(self.city, function() self:openPause() end))
    self:notice('start')
end

-- Leaves the saved game behind and builds the city again as it was on the first day.
function Streets:startOver()
    Saves.remove()
    scene.replace(Boot(Streets({}, true)))
end

function Streets:finish()
    sound.play('ending')
    self.city.triumph = nil
    self.city.cheer = 0
    self:showScreen('ending', Ending(self))
end

-- Darkens the picture, calls the method that changes the mode and clears the picture again.
function Streets:change(method)
    self.next = self.next or method
end

function Streets:updateCover(dt)
    self.cover = m.moveToward(self.cover, self.next and 1 or 0, dt / Streets.fadeTime)
    if self.next and self.cover >= 1 then
        local method = self.next
        self.next = nil
        method(self)
    end
end

function Streets:notice(key)
    if self.mode == 'play' then
        self.screen:notice(key)
    end
end

function Streets:canOpen()
    return self.mode == 'play' and not self.next and not self.city.triumph and scene.top() == self and not scene.transitioning()
end

function Streets:openPause()
    if self:canOpen() then
        scene.push(Pause(self))
    end
end

function Streets:openMap()
    if self:canOpen() then
        sound.play('click')
        scene.push(Map(self.city))
    end
end

function Streets:covered()
    self.screen:setVisible(false)
    self.city.view:grab(false)
    self:keepScreenOn(false)
    input.clearVirtual()
end

function Streets:uncovered()
    self.screen:setVisible(true)
    self.city.view:grab(self.mode == 'play')
    self:keepScreenOn(self.mode == 'play')
    local rich = preferences.get('detail') == 'rich'
    if rich ~= self.city.rich then
        self.city:setDetail(rich)
    end
end

-- Reads what the player does with the hands and the feet: the way along the ground as the camera looks, and the pedals and the wheel of a car. The stick and the keys drive too, for devices without triggers. The select button of a remote, which is Enter, acts while a prompt shows and otherwise jumps on foot. At the wheel it is the gas, so a thumb that presses the surface of a remote steers with the same touch. The play button of a remote, which gets out of a car that stands, is its hand brake on the way.
function Streets:readIntent()
    local x, y = input.vector('move')
    local right, ahead = self.city.view:ground()
    local pedals = input.value('throttle')
    local gas, brake = math.max(0, pedals), math.max(0, -pedals)
    local across, along = Streets.squareStick(x, y)
    if pedals == 0 then
        gas, brake = math.max(0, -along), math.max(0, along)
    end
    self.walk = m.vec2(x, y)
    local jumps = not self.selecting and not (input.down('select') and self.city.prompt)
    return {direction = right * x - ahead * y, sprint = input.down('sprint'), jump = jumps and (input.stepPressed('jump') or input.stepPressed('select')), gas = gas, brake = brake, steering = Streets.easeSteering(across), handBrake = input.down('handBrake') or input.down('leave')}
end

-- Takes a stick from its circle to a square, so a push to a corner, or two keys at once, gives the whole gas with the whole turn.
function Streets.squareStick(x, y)
    local longest = math.max(math.abs(x), math.abs(y))
    if longest == 0 then
        return 0, 0
    end
    local reach = math.min(math.sqrt(x * x + y * y), 1) / longest
    return x * reach, y * reach
end

-- The turn of the wheel for a push of a stick, which is fine around its middle and whole at its end, as a key always is.
function Streets.easeSteering(push)
    return push * m.lerp(0.35, 1, math.abs(push))
end

-- The place of the weapon whose key was pressed, or `nil`.
function Streets.readWeapon()
    for index = 1, 4 do
        if input.pressed('weapon' .. index) then
            return index
        end
    end
end

function Streets:fixedUpdate(step)
    if self.mode == 'play' then
        self.city:step(step, self:readIntent())
    elseif self.mode then
        self.city:step(step, {direction = m.vec3(0, 0, 0), gas = 0, brake = 0, steering = 0, handBrake = true})
    end
end

function Streets:update(dt)
    self:updateCover(dt)
    if self.mode ~= 'play' then
        return
    end
    if input.pressed('pause') then
        self:openPause()
        return
    elseif input.pressed('map') then
        self:openMap()
        return
    end

    local driving = self.city.player.car ~= nil
    local selects = not driving and self.city.prompt ~= nil and input.pressed('select')
    self.selecting = selects or self.selecting and input.down('select')

    -- The pedal that a gamepad holds as its driver gets out pulls no trigger.
    self.trigger = not driving and (input.pressed('fire') or self.trigger and input.down('fire'))
    self.city:update(dt, {
        act = input.pressed('act') or selects or driving and input.pressed('leave'),
        acting = input.down('act') or self.selecting,
        fire = not driving and input.pressed('fire'),
        firing = self.trigger,
        aim = input.down('aim'),
        weapon = self:readWeapon(),
        nextWeapon = input.pressed('nextWeapon') and 1 or input.pressed('lastWeapon') and -1 or nil,
        horn = input.pressed('horn'),
    })
    self.screen:update()
    if self.city.triumph and self.city.triumph >= City.triumphTime then
        self:change(self.finish)
    end
end

function Streets:lateUpdate(dt)
    if self.mode == 'play' then
        self.city.view:update(dt, self.walk)
        local room = self.city.player.car and Streets.carRoom or Streets.footRoom
        self.city.crowns:update(dt, self.city.view.camera.position, self.city.player.position + m.vec3(0, 1.1, 0), room)
        self.city:show(dt)
        self:listen(dt)
    else
        self:drift(dt)
    end
end

-- Moves the city behind the title and the ending.
function Streets:drift(dt)
    self.city:move(dt)
    self.city.robots:update(dt)
    self.city.view:drift(dt)
    self.city:show(dt)
    self:listen(dt)
    sound.updateMusic(dt, false)
end

function Streets:listen(dt)
    self.city.view:listen()
    self.ambience:update(dt)
end

function Streets:render()
    self.city:render()
    if self.mode == 'play' then
        markers.draw(self.city)
        self.screen:draw()
    end
    self:drawCover()
end

-- Darkens the picture between the modes, during a faint and under the pause menu.
function Streets:drawCover()
    local cover = math.max(self.cover, self.mode == 'play' and self.city:veil() or 0, haylen.paused() and 0.45 or 0)
    if cover > 0 then
        graphics2d.beginScreen()
        graphics2d.drawRect(graphics2d.canvasBounds(), m.color('#FF1E1B33'):withAlpha(cover))
    end
end

return Streets
