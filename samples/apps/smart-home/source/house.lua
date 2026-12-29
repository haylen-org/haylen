-- The home of the app, an autoload, so it runs from the start of the app whether a window shows it or not, such as while a tap on the watch woke the app in the background. It keeps what the person chose in the preferences, answers what the watch asks for and shares every change with the watch.
local events = require('haylen.events')
local haylen = require('haylen')
local log = require('haylen.log')
local preferences = require('haylen.preferences')
local watch = require('home-watch')

local Home = require('home')

local House = {}

-- The launch argument that starts the app with a home that nobody touched yet, as the UI tests do.
House.freshArgument = '--fresh-home'
-- The seconds that a change waits for the next one, so a slider that moves is kept and shared a few times and not in every frame.
House.settleSeconds = 0.5

function House:start()
    self.home = Home.new()
    local choices = preferences.get('home')
    if choices and not House.startsFresh() then
        self.home:restore(choices)
    end
    events.on('appBackground', function() self:keep() end, {owner = self})
    if watch.supported() then
        watch.onRequest(function(request) return self:answer(request) end, {owner = self})
        watch.on('failed', function(failure) log.warning(failure.message) end, {owner = self})
    end
    self:share()
end

-- The headless tour checks the home from its first state too.
function House.startsFresh()
    if haylen.platform == 'headless' then
        return true
    end
    for _, argument in ipairs(haylen.launchArguments()) do
        if argument == House.freshArgument then
            return true
        end
    end
    return false
end

function House:update(dt)
    self.home:update(dt)
    if self.shared == self.home.revision then
        return
    end
    self.waited = self.waited + dt
    if self.waited >= House.settleSeconds then
        self:keep()
        self:share()
    end
end

function House:stop()
    self:keep()
end

-- Stores what the person chose. The engine writes the preferences to the disk when the app goes to the background or stops.
function House:keep()
    preferences.set('home', self.home:choices())
end

function House:share()
    self.shared, self.waited = self.home.revision, 0
    if watch.supported() then
        watch.share(self:state())
    end
end

-- Does what the watch asks for and returns the state of the home. The system may end an app that a watch woke at any moment, so the change reaches the disk at once.
function House:answer(request)
    if request.device then
        if self.home:setDevice(request.device, request.on) then
            self:keep()
            preferences.save()
            self:share()
        else
            log.warning('The watch asked for the device "' .. request.device .. '", which the home does not have.')
        end
    end
    return self:state()
end

-- The state of the home for the watch: `home` with every room and its devices, and `glance` with the few readings that show on the face of the watch.
function House:state()
    local home = self.home
    local rooms, byId = {}, {}
    for index, room in ipairs(home.rooms) do
        rooms[index] = {id = room.id, name = room.text, devices = {}}
        byId[room.id] = rooms[index]
    end
    for _, device in ipairs(Home.devices) do
        local devices = byId[device.room].devices
        devices[#devices + 1] = {id = device.id, kind = device.kind, name = device.text, on = home:deviceOn(device), state = home:deviceState(device)}
    end
    local lights = 0
    for _, room in ipairs(home.rooms) do
        lights = lights + room.lights
    end
    return {
        home = {scene = home:sceneText(), rooms = rooms},
        glance = {scene = home:sceneText(), lightsOn = home:lightsOn(), lights = lights, doorsLocked = #home.locks - home:unlockedDoors(), doors = #home.locks},
    }
end

return House
