-- The matrices of the copies of a batch, which the plants, the grass and the animals draw as.
local Copies = {}

-- Writes from the float after `first` on the matrix by columns of a copy that stands up, turned by `turn` around the up axis.
function Copies.write(matrices, first, x, y, z, turn, scale)
    local cosine, sine = math.cos(turn) * scale, math.sin(turn) * scale
    matrices:set(first + 1, cosine, 0, -sine, 0, 0, scale, 0, 0, sine, 0, cosine, 0, x, y, z, 1)
end

return Copies
