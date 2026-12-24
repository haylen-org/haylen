-- The launch arguments, with which a capture or a UI test opens the moment that it looks at: `--play` starts the game at once, `--hour <hour>` at an hour of the day, `--storm` in a storm, `--place <place>` at a place of the city and `--drive` at the wheel of the van. A place and the wheel start a new game.
local config = require('config')

local Launch = {}

-- The places that `--place` names, each a point of the map with the way the mechanic looks.
Launch.places = {
    kiosk = config.start,
    harbor = {x = -120, z = 132, angle = 0},
    quay = {x = -120, z = 292, angle = 0},
    downtown = {x = 120, z = -100, angle = math.pi},
    park = {x = 132, z = 168, angle = 1.2},
    hill = {x = 196, y = 6.3, z = 196, angle = -2.4},
    coast = {x = 196, y = 6.3, z = 196, angle = 0.74},
}

function Launch.read(arguments)
    local launch = {}
    for index, argument in ipairs(arguments) do
        local value = arguments[index + 1]
        if argument == '--play' then
            launch.play = true
        elseif argument == '--storm' then
            launch.storm = true
        elseif argument == '--drive' then
            launch.drive = true
        elseif argument == '--hour' then
            launch.hour = tonumber(value)
            if not launch.hour or launch.hour < 0 or launch.hour >= 24 then
                error(string.format('The launch argument "--hour" takes an hour from 0 up to 24, such as "21.5", not "%s".', tostring(value)))
            end
        elseif argument == '--place' then
            launch.place = Launch.places[value] or error(string.format('The launch argument "--place" takes "kiosk", "harbor", "quay", "downtown", "park", "hill" or "coast", not "%s".', tostring(value)))
        end
    end
    if launch.drive then
        if launch.place then
            error('The launch arguments "--drive" and "--place" do not go together, because the van waits beside the kiosk.')
        end
        launch.place = Launch.places.kiosk
    end
    launch.play = launch.play or launch.storm or launch.drive or launch.hour ~= nil or launch.place ~= nil
    return launch
end

return Launch
