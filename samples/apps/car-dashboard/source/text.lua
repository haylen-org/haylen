local Text = {}

local cache = {}
local cacheSize = 64

function Text.format(pattern, value, step)
    local rounded = math.floor(value / step + 0.5)
    local steps = cache[pattern]
    if not steps then
        steps = {}
        cache[pattern] = steps
    end
    local bucket = steps[step]
    if not bucket then
        bucket = {values = {}, strings = {}}
        steps[step] = bucket
    end
    local slot = rounded % cacheSize + 1
    if bucket.values[slot] ~= rounded then
        bucket.values[slot] = rounded
        bucket.strings[slot] = string.format(pattern, rounded * step):gsub('%.', ',')
    end
    return bucket.strings[slot]
end

local clocks, durations = {}, {}

function Text.clock(seconds)
    local minutes = math.floor(seconds / 60) % 1440
    if not clocks[minutes] then
        clocks[minutes] = string.format('%02d:%02d', minutes // 60, minutes % 60)
    end
    return clocks[minutes]
end

function Text.distance(meters, instruction)
    if meters < 995 then
        return Text.format(instruction and 'Em %.0f m' or '%.0f m', math.max(0, meters), 10)
    end
    if meters >= 10e3 then
        return Text.format(instruction and 'Em %.0f km' or '%.0f km', meters / 1000, 1)
    end
    return Text.format(instruction and 'Em %.1f km' or '%.1f km', meters / 1000, 0.1)
end

function Text.duration(seconds)
    local minutes = math.floor(seconds / 60)
    local slot = minutes % cacheSize + 1
    local entry = durations[slot]
    if not entry or entry.minutes ~= minutes then
        local text = minutes < 60 and string.format('%d min', minutes) or string.format('%dh %02d min', minutes // 60, minutes % 60)
        entry = {minutes = minutes, text = text}
        durations[slot] = entry
    end
    return entry.text
end

return Text
