-- The home that the panel controls: the time of the day, which runs a minute every second, the rooms with their lights, the climate, the doors and the alarm, the sun on the roof, the battery and what the home uses, the blinds, the speaker and the washer, the scenes that set many of them at once and the events at the door. It changes on its own as the day goes on, and the panel only reads it and asks it to change.
local Home = {}
Home.__index = Home

-- One second of the app is one minute of the simulated day.
Home.minutesPerSecond = 1
Home.startMinute = 18 * 60 + 24
Home.minutesPerDay = 24 * 60
Home.sunrise, Home.sunset = 6 * 60, 20 * 60
Home.daysShown = 7
-- The kilowatts of what never turns off, such as the fridge and the router.
Home.baseLoad = 0.35
-- The slots of the day that the charts plot, five for every hour.
Home.slots, Home.slotMinutes = 120, 12

local weekdays = {'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'}
Home.dayNames = {Mon = 'Monday', Tue = 'Tuesday', Wed = 'Wednesday', Thu = 'Thursday', Fri = 'Friday', Sat = 'Saturday', Sun = 'Sunday'}
local weather = {
    {icon = 'partly', text = 'Partly cloudy', mean = 18, swing = 6},
    {icon = 'rain', text = 'Light rain', mean = 15, swing = 4},
    {icon = 'cloud', text = 'Cloudy', mean = 16, swing = 5},
    {icon = 'sun', text = 'Sunny', mean = 19, swing = 6},
    {icon = 'partly', text = 'Partly cloudy', mean = 17, swing = 5},
}

-- The colors a light takes, by name, as the panel paints them.
Home.lightColors = {
    {id = 'warm', text = 'Warm', color = '#FFFFB547'},
    {id = 'daylight', text = 'Daylight', color = '#FFFFF1D6'},
    {id = 'cool', text = 'Cool', color = '#FFBFE3FF'},
    {id = 'violet', text = 'Violet', color = '#FFB79CFF'},
}

-- The doors that a scene locks: the patio stays open while the family is home in the day, and every door locks for the night and when everyone is away.
Home.dayLocks = {front = true, garage = true, patio = false}
Home.allLocks = {front = true, garage = true, patio = true}

-- What each scene sets: the brightness of every room and the color of its lights, the blinds, the alarm, the locks of the doors, the target and the mode of the climate.
Home.scenes = {
    home = {text = 'Arrive home', short = 'Home', icon = 'sun', rooms = {living = 70, kitchen = 90, bedroom = 40, office = 0}, color = 'daylight', blinds = 100, alarm = 'off', locks = Home.dayLocks, target = 21.5, mode = 'heat'},
    away = {text = 'Away', short = 'Away', icon = 'lock', rooms = {living = 0, kitchen = 0, bedroom = 0, office = 0}, color = 'warm', blinds = 30, alarm = 'away', locks = Home.allLocks, target = 17, mode = 'auto'},
    movie = {text = 'Movie', short = 'Movie', icon = 'film', rooms = {living = 15, kitchen = 0, bedroom = 0, office = 0}, color = 'violet', blinds = 0, alarm = 'off', locks = Home.dayLocks, target = 22, mode = 'heat'},
    night = {text = 'Night', short = 'Night', icon = 'moon', rooms = {living = 0, kitchen = 0, bedroom = 10, office = 0}, color = 'warm', blinds = 0, alarm = 'home', locks = Home.allLocks, target = 19, mode = 'auto'},
}
Home.sceneOrder = {'home', 'away', 'movie', 'night'}
Home.startScene = 'home'

-- The devices of each room that turn on and off, which the watch lists: the lights of every room, the blinds, which count as on while they are open, and the washer.
Home.devices = {
    {id = 'living.lights', room = 'living', kind = 'lights', text = 'Lights'},
    {id = 'living.blinds', room = 'living', kind = 'blinds', text = 'Blinds'},
    {id = 'kitchen.lights', room = 'kitchen', kind = 'lights', text = 'Lights'},
    {id = 'kitchen.washer', room = 'kitchen', kind = 'washer', text = 'Washer'},
    {id = 'bedroom.lights', room = 'bedroom', kind = 'lights', text = 'Lights'},
    {id = 'office.lights', room = 'office', kind = 'lights', text = 'Lights'},
}

-- The entry sensor, bell and parcel notifications share the activity history.
Home.events = {
    {icon = 'bell', title = 'Doorbell rang', detail = 'Front door'},
    {icon = 'door', title = 'Entry motion detected', detail = 'Front path sensor'},
    {icon = 'parcel', title = 'Parcel delivered', detail = 'Front porch'},
}
Home.eventInterval = 90

function Home.new()
    local self = setmetatable({}, Home)
    self.minute = Home.startMinute
    self.time = 0
    self.rooms = {
        {id = 'living', text = 'Living room', icon = 'sofa', lights = 4},
        {id = 'kitchen', text = 'Kitchen', icon = 'kitchen', lights = 3},
        {id = 'bedroom', text = 'Bedroom', icon = 'bed', lights = 2},
        {id = 'office', text = 'Office', icon = 'desk', lights = 2},
    }
    self.climate = {current = 20.6, humidity = 44}
    self.locks = {
        {id = 'front', text = 'Front door'},
        {id = 'garage', text = 'Garage'},
        {id = 'patio', text = 'Patio door'},
    }
    self.speaker = {volume = 40, playing = false, cursor = 0}
    self.washer = {running = true, total = 95, left = 41}
    self.battery = 0.58
    self:setScene(Home.startScene)
    self.usage = {}
    self.solarCurve = {}
    local estimate = 0
    for slot = 1, Home.slots do
        local minute = (slot - 1) * Home.slotMinutes
        local usage = Home.usualUsage(minute)
        self.usage[slot] = usage
        self.solarCurve[slot] = Home.solarAt(minute)
        estimate = estimate + usage * Home.slotMinutes / 60
    end
    self.dailyEnergy = {}
    for index, factor in ipairs({0.92, 1.12, 0.84, 1.02, 1.24, 1.05}) do
        self.dailyEnergy[index] = estimate * factor
    end
    self.dailyEnergy[Home.daysShown] = estimate * self:usualShare() * 0.94
    self.nextEvent = 20
    self.eventIndex = 1
    self.activity = {}
    for index, age in ipairs({17, 34, 51}) do
        local event = Home.events[#Home.events - index + 1]
        self.activity[index] = {icon = event.icon, title = event.title, detail = event.detail, minute = self.minute - age}
    end
    self.activityRevision = 1
    self.revision = 0
    return self
end

-- The power of the panels on the roof in kilowatts for a minute of the day: nothing at night and up to 6 kW at noon.
function Home.solarAt(minute)
    local daylight = (minute - Home.sunrise) / (Home.sunset - Home.sunrise)
    if daylight <= 0 or daylight >= 1 then
        return 0
    end
    return 6 * math.sin(daylight * math.pi) ^ 1.6
end

-- The power a home like this one uses at a minute of the day, in kilowatts, which fills the hours of the chart before the app started: a quiet night, a morning and an evening peak.
function Home.usualUsage(minute)
    local hour = minute / 60
    local morning = 1.6 * math.exp(-((hour - 7.5) / 1.2) ^ 2)
    local evening = 2.4 * math.exp(-((hour - 19.5) / 1.8) ^ 2)
    return 0.4 + morning + evening
end

-- The energy of a usual day in kilowatt-hours, the mean of the days before today.
function Home:usualEnergy()
    local sum = 0
    for index = 1, Home.daysShown - 1 do
        sum = sum + self.dailyEnergy[index]
    end
    return sum / (Home.daysShown - 1)
end

-- The share of its energy that a usual day has used by this minute, so a day that still runs compares with the same hours of the others.
function Home:usualShare()
    local minuteOfDay, whole, soFar = self.minute % Home.minutesPerDay, 0, 0
    for slot = 0, Home.slots - 1 do
        local usage = Home.usualUsage(slot * Home.slotMinutes)
        whole = whole + usage
        soFar = soFar + usage * math.max(0, math.min(1, minuteOfDay / Home.slotMinutes - slot))
    end
    return soFar / whole
end

-- What today will have used at midnight when the rest of it goes as usual.
function Home:expectedEnergy()
    return self.dailyEnergy[Home.daysShown] + self:usualEnergy() * (1 - self:usualShare())
end

-- How much more a day used than a usual one as a share, less than zero when it used less. Today compares with the same hours.
function Home:energyDifference(index)
    local usual = self:usualEnergy()
    if index == Home.daysShown then
        usual = usual * self:usualShare()
    end
    return self.dailyEnergy[index] / usual - 1
end

-- The share of the day from 0 at midnight to 1 at the next one.
function Home:dayShare()
    return (self.minute % (24 * 60)) / (24 * 60)
end

-- The power the home uses in kilowatts: a base, the lights, the climate working toward its target, the washer and the speaker.
function Home:devicePower()
    local lights = 0
    for _, room in ipairs(self.rooms) do
        if room.on then
            lights = lights + room.lights * 0.009 * room.level / 100
        end
    end
    local difference = self.climate.target - self.climate.current
    local mode = self.climate.mode
    local running = mode == 'auto' or (mode == 'heat' and difference > 0) or (mode == 'cool' and difference < 0)
    local climate = running and math.min(2.4, math.abs(difference) * 1.6) or 0
    local washer = self.washer.running and 0.8 + 0.6 * math.max(0, math.sin(self.time * 0.9)) or 0
    local speaker = self.speaker.playing and 0.03 or 0
    return lights, climate, washer, speaker
end

function Home:consumption()
    local lights, climate, washer, speaker = self:devicePower()
    return Home.baseLoad + lights + climate + washer + speaker
end

function Home:usageDay(index)
    local day = math.floor(self.minute / Home.minutesPerDay)
    return weekdays[(day + index - 1) % #weekdays + 1]
end

function Home:weather(offset)
    local day = math.floor(self.minute / Home.minutesPerDay) + offset
    return weather[day % #weather + 1], weekdays[(day + 6) % #weekdays + 1]
end

function Home:solar()
    return Home.solarAt(self.minute % (24 * 60))
end

-- What the battery gives, positive, or takes, negative, in kilowatts, and what the grid gives once the battery is empty or full.
function Home:balance()
    local surplus = self:solar() - self:consumption()
    if surplus > 0 then
        local charging = self.battery < 1 and math.min(surplus, 3.5) or 0
        return -charging, -(surplus - charging)
    end
    local giving = self.battery > 0.08 and math.min(-surplus, 3.5) or 0
    return giving, -surplus - giving
end

function Home:batteryText()
    local giving = self:balance()
    if math.abs(giving) < 0.05 then
        return 'Resting'
    end
    return giving > 0 and 'Powering the home' or 'Charging from the sun'
end

function Home:update(dt)
    self.time = self.time + dt
    local minutes = dt * Home.minutesPerSecond
    local day = math.floor(self.minute / Home.minutesPerDay)
    local endOfDay = (day + 1) * Home.minutesPerDay
    local consumption = self:consumption()
    local applied = math.min(minutes, endOfDay - self.minute)
    self.dailyEnergy[Home.daysShown] = self.dailyEnergy[Home.daysShown] + consumption * applied / 60
    self.minute = self.minute + minutes
    if self.minute >= endOfDay then
        table.remove(self.dailyEnergy, 1)
        self.dailyEnergy[Home.daysShown] = consumption * (minutes - applied) / 60
    end

    -- The battery of 13.5 kWh follows the balance of the sun and the home.
    local battery = self:balance()
    self.battery = math.max(0.08, math.min(1, self.battery - battery * minutes / 60 / 13.5))

    -- The room warms or cools toward the target, and the air dries a little while the heating runs.
    local climate = self.climate
    if climate.mode ~= 'off' then
        local direction = climate.target - climate.current
        local allowed = (climate.mode == 'heat' and direction > 0) or (climate.mode == 'cool' and direction < 0) or climate.mode == 'auto'
        if allowed then
            climate.current = climate.current + math.max(-1, math.min(1, direction)) * minutes * 0.02
        end
    end
    climate.current = climate.current + (self:outdoorTemperature() - climate.current) * minutes * 0.001
    climate.humidity = 44 + 5 * math.sin(self.time * 0.05)

    -- The washer counts down and stops at the end of its program.
    local washer = self.washer
    if washer.running then
        washer.left = washer.left - minutes
        if washer.left <= 0 then
            washer.left, washer.running = 0, false
            self.revision = self.revision + 1
            self:notify('The laundry cycle finished.')
        end
    end

    local slot = math.floor(self.minute % Home.minutesPerDay / Home.slotMinutes) + 1
    self.usage[slot] = self:consumption()

    self.nextEvent = self.nextEvent - dt
    if self.nextEvent <= 0 then
        self.nextEvent = self.nextEvent + Home.eventInterval
        self:recordEntry(Home.events[self.eventIndex])
        self.eventIndex = self.eventIndex % #Home.events + 1
    end
end

function Home:outdoorTemperature()
    local today = self:weather(0)
    return today.mean + today.swing * math.sin((self:dayShare() - 0.3) * math.pi * 2)
end

function Home:notify(text)
    if self.onNotice then
        self.onNotice(text)
    end
end

function Home:recordEntry(event)
    table.insert(self.activity, 1, {icon = event.icon, title = event.title, detail = event.detail, minute = self.minute})
    if #self.activity > 5 then
        table.remove(self.activity)
    end
    self.activityRevision = self.activityRevision + 1
    self:notify(event.title .. ' · ' .. event.detail)
end

-- Sets everything a scene holds: the lights of every room and their color, the blinds, the alarm, the locks, the climate and the music.
function Home:setScene(id)
    local scene = Home.scenes[id]
    self.scene = id
    for _, room in ipairs(self.rooms) do
        room.level = scene.rooms[room.id]
        room.on = room.level > 0
        room.color = scene.color
    end
    for _, lock in ipairs(self.locks) do
        lock.locked = scene.locks[lock.id]
    end
    self.blinds = scene.blinds
    self.alarm = scene.alarm
    self.climate.target = scene.target
    self.climate.mode = scene.mode
    self.climate.activeMode = scene.mode
    self.speaker.playing = false
end

function Home:applyScene(id)
    self:setScene(id)
    self.revision = self.revision + 1
    self:notify(Home.scenes[id].text .. ' scene is active.')
end

function Home:sceneText()
    return self.scene and Home.scenes[self.scene].text or 'Custom scene'
end

function Home:room(id)
    for _, room in ipairs(self.rooms) do
        if room.id == id then
            return room
        end
    end
    error('There is no room with the id "' .. id .. '".')
end

function Home:customize()
    self.scene = nil
    self.revision = self.revision + 1
end

function Home:adjustTemperature(delta)
    self.climate.target = math.max(10, math.min(30, self.climate.target + delta))
    self:customize()
end

function Home:setClimateMode(mode)
    self.climate.mode = mode
    if mode ~= 'off' then
        self.climate.activeMode = mode
    end
    self:customize()
end

function Home:toggleClimate()
    self:setClimateMode(self.climate.mode == 'off' and self.climate.activeMode or 'off')
end

function Home:setRoomPower(room, on)
    room.on = on
    if on and room.level == 0 then
        room.level = 60
    end
    self:customize()
end

-- Turns the lights of every room on, each at the brightness it had, or off.
function Home:setEveryLight(on)
    for _, room in ipairs(self.rooms) do
        self:setRoomPower(room, on)
    end
end

function Home:setRoomLevel(room, level)
    room.level, room.on = level, level > 0
    self:customize()
end

function Home:setRoomColor(room, color)
    room.color, room.on = color, true
    room.level = math.max(room.level, 10)
    self:customize()
end

function Home:togglePlayback()
    self.speaker.playing = not self.speaker.playing
    self.revision = self.revision + 1
end

function Home:toggleWasher()
    local washer = self.washer
    if washer.left <= 0 then
        washer.left = washer.total
    end
    washer.running = not washer.running
    self.revision = self.revision + 1
end

function Home:setBlinds(position)
    self.blinds = position
    self:customize()
end

function Home:deviceOn(device)
    if device.kind == 'blinds' then
        return self.blinds > 0
    elseif device.kind == 'washer' then
        return self.washer.running
    end
    return self:room(device.room).on
end

-- What a device does now, in the few words that a watch has room for.
function Home:deviceState(device)
    if device.kind == 'blinds' then
        return self.blinds > 0 and string.format('%d%% open', self.blinds) or 'Closed'
    elseif device.kind == 'washer' then
        return self.washer.running and 'Washing' or (self.washer.left > 0 and 'Paused' or 'Ready')
    end
    local room = self:room(device.room)
    return room.on and string.format('%d%%', room.level) or 'Off'
end

-- Turns the device with the id on or off and returns whether the home has it. A device that is that way already stays as it is, so a request that arrives twice changes nothing the second time.
function Home:setDevice(id, on)
    for _, device in ipairs(Home.devices) do
        if device.id == id then
            if self:deviceOn(device) == on then
                return true
            end
            if device.kind == 'blinds' then
                self:setBlinds(on and 100 or 0)
            elseif device.kind == 'washer' then
                self:toggleWasher()
            else
                self:setRoomPower(self:room(device.room), on)
            end
            return true
        end
    end
    return false
end

-- What the person chose, without the clock, the weather and the readings, which the simulation makes again at every start.
function Home:choices()
    local rooms, locks = {}, {}
    for _, room in ipairs(self.rooms) do
        rooms[room.id] = {on = room.on, level = room.level, color = room.color}
    end
    for _, lock in ipairs(self.locks) do
        locks[lock.id] = lock.locked
    end
    return {
        scene = self.scene, rooms = rooms, locks = locks, blinds = self.blinds, alarm = self.alarm, volume = self.speaker.volume,
        climate = {target = self.climate.target, mode = self.climate.mode, activeMode = self.climate.activeMode},
        washer = {running = self.washer.running, left = self.washer.left},
    }
end

-- Sets the home as `Home:choices` returned it.
function Home:restore(choices)
    self.scene = choices.scene
    for _, room in ipairs(self.rooms) do
        local chosen = choices.rooms[room.id]
        room.on, room.level, room.color = chosen.on, chosen.level, chosen.color
    end
    for _, lock in ipairs(self.locks) do
        lock.locked = choices.locks[lock.id]
    end
    self.blinds, self.alarm, self.speaker.volume = choices.blinds, choices.alarm, choices.volume
    self.climate.target, self.climate.mode, self.climate.activeMode = choices.climate.target, choices.climate.mode, choices.climate.activeMode
    self.washer.running, self.washer.left = choices.washer.running, choices.washer.left
    self.revision = self.revision + 1
end

-- The number of lights that are on, over every room.
function Home:lightsOn()
    local count = 0
    for _, room in ipairs(self.rooms) do
        if room.on then
            count = count + room.lights
        end
    end
    return count
end

function Home:unlockedDoors()
    local count = 0
    for _, lock in ipairs(self.locks) do
        if not lock.locked then
            count = count + 1
        end
    end
    return count
end

return Home
