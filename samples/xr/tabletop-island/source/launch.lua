-- The launch arguments, with which a capture or a UI test opens the moment that it looks at: `--hour <hour>` starts at an hour of the day, from 0 to 24, and `--after <seconds>` lets the island live for some seconds before it shows.
local Launch = {}

-- The most seconds that `--after` takes, two days of the island.
Launch.most = 360

function Launch.number(argument, value, most)
    local number = tonumber(value)
    if not number or number < 0 or number > most then
        error(string.format('The launch argument "%s" takes a number from 0 to %d, not "%s".', argument, most, tostring(value)))
    end
    return number
end

function Launch.read(arguments)
    local launch = {after = 0}
    for index, argument in ipairs(arguments) do
        if argument == '--hour' then
            launch.hour = Launch.number(argument, arguments[index + 1], 24)
        elseif argument == '--after' then
            launch.after = Launch.number(argument, arguments[index + 1], Launch.most)
        end
    end
    return launch
end

return Launch
