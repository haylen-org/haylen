-- The matrices of the copies of a batch, which the plants and the stones of the islands draw as.
local collections = require('haylen.collections')

local Copies = {}

-- Writes from the float after `first` on the matrix by columns of a copy that stands up, turned by `turn` around the up axis.
function Copies.write(matrices, first, x, y, z, turn, scale)
    local cosine, sine = math.cos(turn) * scale, math.sin(turn) * scale
    matrices[first + 1], matrices[first + 2], matrices[first + 3], matrices[first + 4] = cosine, 0, -sine, 0
    matrices[first + 5], matrices[first + 6], matrices[first + 7], matrices[first + 8] = 0, scale, 0, 0
    matrices[first + 9], matrices[first + 10], matrices[first + 11], matrices[first + 12] = sine, 0, cosine, 0
    matrices[first + 13], matrices[first + 14], matrices[first + 15], matrices[first + 16] = x, y, z, 1
end

-- The matrices of a list of places, each a table with `x`, `y`, `z`, `turn` and `scale`.
function Copies.fromPlaces(places)
    local matrices = collections.newFloatBuffer(#places * 16)
    for index, place in ipairs(places) do
        Copies.write(matrices, (index - 1) * 16, place.x, place.y, place.z, place.turn, place.scale)
    end
    return matrices
end

-- The matrices of what `terrain:scatter` placed, eight floats for each copy that stands up: its position, its rotation around the up axis as a quaternion and its scale.
function Copies.fromScatter(placed)
    local count = #placed // 8
    local matrices = collections.newFloatBuffer(count * 16)
    for copy = 0, count - 1 do
        local from = copy * 8
        local turn = 2 * math.atan(placed[from + 5], placed[from + 7])
        Copies.write(matrices, copy * 16, placed[from + 1], placed[from + 2], placed[from + 3], turn, placed[from + 8])
    end
    return matrices
end

return Copies
