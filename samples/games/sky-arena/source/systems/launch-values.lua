-- Reads the launch arguments of the game and of its server, which come as `--<key> <value>`.
local LaunchValues = {}

function LaunchValues.read(arguments)
    local values = {}
    for index = 1, #arguments - 1 do
        local key = arguments[index]:match('^%-%-(%a+)$')
        if key then
            values[key] = arguments[index + 1]
        end
    end
    return values
end

-- Returns the check that `--check <seconds>` asks for, on the network that `--network <profile>` names and with a host who leaves after `--leave <seconds>`, or nothing.
function LaunchValues.check(values, way)
    local seconds = tonumber(values.check)
    if seconds then
        return require('systems.match-check').new(way, seconds, values.network, tonumber(values.leave))
    end
end

return LaunchValues
