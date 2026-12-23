-- The launch arguments, with which a capture or a UI test opens the moment that it looks at: `--play` starts a voyage at once, `--phase <phase>` starts it in a phase of the day and `--place <place>` at a place of the cove.
local config = require('config')

local Launch = {}

-- The places that `--place` names, each a point of the map.
Launch.places = {
    camp = config.start,
    dock = {x = config.dock.x, z = config.dock.z - config.dock.length / 2 - 1.5},
    beacon = {x = config.beacons[1].x + 3.4, z = config.beacons[1].z + 3.4},
}

function Launch.read(arguments)
    local launch = {}
    for index, argument in ipairs(arguments) do
        local value = arguments[index + 1]
        if argument == '--play' then
            launch.play = true
        elseif argument == '--phase' then
            if not config.day[value] or value == 'start' then
                error(string.format('The launch argument "--phase" takes "dawn", "day", "dusk" or "night", not "%s".', tostring(value)))
            end
            launch.phase = value
        elseif argument == '--place' then
            launch.place = Launch.places[value] or error(string.format('The launch argument "--place" takes "camp", "dock" or "beacon", not "%s".', tostring(value)))
        end
    end
    launch.play = launch.play or launch.phase ~= nil or launch.place ~= nil
    return launch
end

return Launch
