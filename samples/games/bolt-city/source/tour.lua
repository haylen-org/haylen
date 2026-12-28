-- The automatic run of the headless platform: it plays the task of the old town through the actions of the player, from the talk at the kiosk over the delivery with the van to the repair of the relay, uses each weapon on a robot and quits, so an unattended run checks the whole game. A step that takes too long fails the run.
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local m = require('haylen.math')
local timer = require('haylen.timer')

local Saves = require('systems.saves')
local config = require('config')

local Tour = {}

-- The seconds between two looks at where the player is.
Tour.beat = 0.05

-- The way of the van in the right lanes of the streets, whose corners lie between the four doors of the delivery.
Tour.route = {{-158, -143}, {-158, -159}, {-147, -158}, {-83, -158}, {-82, -147}, {-82, -83}, {-93, -82}, {-156, -82}, {-158, -93}, {-158, -150}}

-- The speed of the van in meters per second on a straight street and before a corner.
Tour.speeds = {straight = 11, corner = 3.6}

-- The seconds after which a car that does not move is held by something, the longer ones for a car that waits behind another one, such as at a red light, and for how long it then backs away.
Tour.patience = {held = 1.5, waiting = 15}
Tour.backing = 1.8

function Tour.fail(what)
    local place = Tour.city().player.position
    error(string.format('The tour could not %s. The player stands at %.1f, %.1f, %.1f.', what, place.x, place.y, place.z), 0)
end

function Tour.city()
    return Tour.streets.city
end

-- Waits until the check answers true, and calls `act` with the seconds that went by before every look.
function Tour.waitFor(what, seconds, check, act)
    local passed = 0
    while not check() do
        if passed > seconds then
            Tour.fail(what)
        end
        if act then
            act(passed)
        end
        timer.waitAsync(Tour.beat, {owner = Tour}):await()
        passed = passed + Tour.beat
    end
end

function Tour.press(action)
    input.setVirtualButton(action, true)
    timer.waitAsync(Tour.beat, {owner = Tour}):await()
    input.setVirtualButton(action, false)
    timer.waitAsync(Tour.beat, {owner = Tour}):await()
end

function Tour.distance(x, z)
    local place = Tour.city().player.position
    return math.sqrt((place.x - x) ^ 2 + (place.z - z) ^ 2)
end

-- Does what the prompt offers once it is the expected one.
function Tour.act(prompt)
    Tour.waitFor('do "' .. prompt .. '"', 6, function() return Tour.city().prompt == prompt end)
    log.info(string.format('The tour does "%s".', prompt))
    Tour.press('act')
end

-- Holds the stick toward a point as the camera looks, and jumps when something stops the player.
function Tour.walk(x, z, near)
    local city = Tour.city()
    local last, since = city.player.position, 0
    Tour.waitFor(string.format('walk to %.1f, %.1f', x, z), 40, function() return Tour.distance(x, z) < near end, function(passed)
        local position = city.player.position
        local toward = m.vec3(x - position.x, 0, z - position.z):normalized()
        local right, ahead = city.view:ground()
        input.setVirtualStick('move', toward:dot(right), -toward:dot(ahead))
        if passed - since > 1 then
            input.setVirtualButton('jump', position:distance(last) < 0.5)
            last, since = position, passed
        else
            input.setVirtualButton('jump', false)
        end
    end)
    input.clearVirtual()
end

-- The meters before the van that have to be free, and the room at which it stands behind another car.
Tour.sight = {far = 14, near = 4}

-- The room before the bow of a car.
function Tour.room(car)
    local eye = car.position + m.vec3(0, 0.8, 0)
    local hit = Tour.city().physics:raycast(m.ray3d(eye, car:forward(), Tour.sight.far), {mask = {'cars'}, ignore = car.body})
    return hit and hit.distance or Tour.sight.far
end

-- Drives the car over its bow to a point, slower the more it has to turn and the nearer another car stands before it. A car that something holds backs away from it, with the wheel turned the other way.
function Tour.drive(x, z)
    local city = Tour.city()
    local moved, backing = 0, 0
    Tour.waitFor(string.format('drive to %.1f, %.1f', x, z), 60, function() return Tour.distance(x, z) < 4.5 end, function(passed)
        local car = city.player.car
        local bow = car:forward()
        local turn = m.wrapAngle(math.atan(x - car.position.x, car.position.z - z) - math.atan(bow.x, -bow.z))
        if passed < backing then
            input.setVirtualStick('move', m.clamp(turn * -1.6, -1, 1), 0.7)
            return
        end

        local wanted = (math.abs(turn) > 0.35 or Tour.distance(x, z) < 16) and Tour.speeds.corner or Tour.speeds.straight
        wanted = wanted * m.saturate((Tour.room(car) - Tour.sight.near) / (Tour.sight.far - Tour.sight.near))
        input.setVirtualStick('move', m.clamp(turn * 1.6, -1, 1), m.clamp((car.ahead - wanted) * 0.35, -0.8, 0.8))
        if math.abs(car.ahead) > 0.4 then
            moved = passed
        elseif passed - moved > (wanted < 1 and Tour.patience.waiting or Tour.patience.held) then
            backing = passed + Tour.backing
            moved = backing
        end
    end)
    input.clearVirtual()
end

function Tour.brake()
    input.setVirtualButton('brake', true)
    Tour.waitFor('stop the car', 8, function() return Tour.city().player.car.speed < 1 end)
    input.setVirtualButton('brake', false)
end

function Tour.deliver()
    local missions = Tour.city().missions
    Tour.walk(-153, -130, 1.2)
    Tour.act('drive')
    for _, corner in ipairs(Tour.route) do
        Tour.drive(corner[1], corner[2])
        log.info(string.format('The van passed %d, %d with %d seconds left.', corner[1], corner[2], missions.left // 1))
        if missions.stage == 'repair' then
            break
        end
    end
    Tour.waitFor('deliver every parcel', 2, function() return missions.stage == 'repair' end)
end

-- Goes to the relay, holds the action and expects that the game was saved with one relay.
function Tour.repair()
    local city = Tour.city()
    local relay = city.missions:mark('old-town', 'relay')
    Tour.walk(-120, -152, 2)
    Tour.walk(relay.x, relay.z, 3.6)
    Tour.waitFor('reach the relay', 5, function() return city.prompt == 'repair' end)
    input.setVirtualButton('act', true)
    Tour.waitFor('repair the relay', config.tasks.repair + 4, function() return city.missions:repaired() == 1 end)
    input.setVirtualButton('act', false)
    Tour.waitFor('save the game', 5, function()
        local saved = Saves.read()
        return saved and saved.story.index == 2
    end)
    log.info('The tour repaired the relay and the game saved it.')
end

-- What the tour does with each weapon: how near a robot it uses it, for how long it holds the trigger, and what has to happen to the robot.
Tour.weapons = {
    {name = 'bolt', reach = 25, hold = Tour.beat, works = function(robot) return not robot.alive end},
    {name = 'bubble', reach = 14, hold = Tour.beat, works = function(robot) return robot.lift > 1 end},
    {name = 'frost', reach = 6, hold = 1.6, works = function(robot) return robot.held and robot.held.kind == 'ice' end},
    {name = 'rocket', reach = 25, hold = Tour.beat, works = function(robot) return not robot.alive end},
}

function Tour.lookAt(robot)
    local city = Tour.city()
    local toward = robot.position - city.player.position
    city.view:lookAlong(m.vec3(toward.x, 0, toward.z):normalized())
    return toward:length()
end

-- Calls a robot for each weapon, goes near it and uses the weapon until it does its work.
function Tour.fight()
    local city = Tour.city()
    Tour.waitFor('cheer', 5, function() return not city.cheer end)
    for index, weapon in ipairs(Tour.weapons) do
        city.player.hearts = config.player.hearts
        while city.arsenal.index ~= index do
            Tour.press('nextWeapon')
        end
        local robot = city.robots:call('sweeper', city.player.position, 'tour')
        if not robot then
            Tour.fail('call a robot')
        end
        Tour.waitFor('use the weapon "' .. weapon.name .. '"', 40, function() return weapon.works(robot) end, function()
            local far = Tour.lookAt(robot) >= weapon.reach
            input.setVirtualStick('move', 0, far and -1 or 0)
            if not far then
                input.setVirtualButton('fire', true)
                timer.waitAsync(weapon.hold, {owner = Tour}):await()
                input.setVirtualButton('fire', false)
            end
        end)
        input.clearVirtual()
        log.info(string.format('The tour used the weapon "%s".', weapon.name))
        city.robots:dismiss('tour')
    end
end

function Tour.start(streets)
    Tour.streets = streets
    Saves.remove()
    haylen.spawn(function()
        while not streets.mode do
            timer.waitAsync(Tour.beat, {owner = Tour}):await()
        end
        streets:change(streets.play)
        Tour.waitFor('start the game', 5, function() return streets.mode == 'play' end)
        timer.waitAsync(1.5, {owner = Tour}):await()
        local baker = Tour.city().missions:goal()
        Tour.walk(baker.x, baker.z + 1.5, 2)
        Tour.act('talk')
        Tour.deliver()
        Tour.brake()
        Tour.act('leave')
        Tour.repair()
        Tour.fight()
        log.info('The tour finished.')
        haylen.quit()
    end, {owner = Tour})
end

return Tour
