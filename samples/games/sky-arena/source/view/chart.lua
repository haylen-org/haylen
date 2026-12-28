-- The chart of a sky: where its bases, islands, islets, boats and animals lie. The same sky always gives the same chart, and pieces that look alike lie far apart, so no eye finds the repetition.
local Modes = require('rules.modes')
local Sky = require('rules.sky')

local Chart = {
    islands = {'crescent', 'volcano', 'village', 'atoll', 'ruins', 'farms', 'camp'},
    islets = {'palm', 'rocks', 'meadow', 'reef', 'wreck', 'bridge', 'nests', 'mark'},
    swimmers = {'freighter', 'sailboat', 'tug', 'yacht', 'whale', 'ray', 'sailboat'},
    bases = {'base-red', 'base-blue'},
}
Chart.__index = Chart

function Chart.new(mode)
    local rules = Modes[mode]
    local self = setmetatable({seed = 40 + rules.bases, places = {}, pieces = {}, floats = {}}, Chart)
    for index = 1, rules.bases do
        local x, y = Sky.base(rules, index)
        self:add(self.pieces, Chart.bases[(index - 1) % 2 + 1], x, y, 880, 1)
    end

    -- The land reaches past the edge of the sky, so the storm shows something below it.
    local reach = rules.radius + 700
    self:scatter(self.pieces, Chart.islands, 620, reach, 1.12, 5000)
    self:scatter(self.pieces, Chart.islets, 235, reach, 0.85, 900, reach * reach // 420000)
    self:scatter(self.floats, Chart.swimmers, 215, reach, 1, 1500, reach * reach // 1100000)
    return self
end

function Chart:random()
    self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
    return (self.seed >> 8) / 0x800000
end

function Chart:add(list, name, x, y, room, scale)
    self.places[#self.places + 1] = {x = x, y = y, room = room}
    list[#list + 1] = {name = name, x = x, y = y, room = room, scale = scale, turn = self:random() * math.pi * 2}
end

-- Throws pieces of one size over the sky, as many as find room or `most` of them. Each one takes the look whose nearest twin is the farthest.
function Chart:scatter(list, names, room, reach, scale, apart, most)
    for _ = 1, 2600 do
        local angle, away = self:random() * math.pi * 2, math.sqrt(self:random()) * reach
        local x, y = math.cos(angle) * away, math.sin(angle) * away
        if self:isFree(x, y, room) then
            self:add(list, Chart.choose(list, names, x, y, apart), x, y, room, scale * (0.92 + self:random() * 0.16))
            if most and #list >= most + (list.before or 0) then
                break
            end
        end
    end
    list.before = #list
end

function Chart:isFree(x, y, room)
    for _, place in ipairs(self.places) do
        local reach = place.room + room
        if (place.x - x) ^ 2 + (place.y - y) ^ 2 < reach * reach then
            return false
        end
    end
    return true
end

function Chart.choose(list, names, x, y, apart)
    local chosen, best = names[1], -1
    for index, name in ipairs(names) do
        local nearest = apart * apart * 4 + index
        for _, piece in ipairs(list) do
            if piece.name == name then
                nearest = math.min(nearest, (piece.x - x) ^ 2 + (piece.y - y) ^ 2)
            end
        end
        if nearest > best then
            chosen, best = name, nearest
        end
    end
    return chosen
end

return Chart
