-- The four pieces of the gallery as data, with the finish that each one wears and whether it moves. Every change goes out as the event "pieceChanged" with the id of the piece, which the sculpture, its label and the bar of the screen follow.
local events = require('haylen.events')

local Collection = {}

-- Each piece with its place along the hall in meters, the color of the wall behind it, its words and its finishes, the first of which it wears at the start.
Collection.pieces = {
    {id = 'tower', name = 'Slow Tide', x = -5.1, wall = '#FF9DB4AB', words = 'Twenty-two boards turn on one pole, and the twist rises and falls like a tide.', finishes = {
        {id = 'terracotta', name = 'Clay', color = '#FFC06A48', roughness = 0.75},
        {id = 'pine', name = 'Pine', color = '#FF3D7566', roughness = 0.6},
        {id = 'chalk', name = 'Chalk', color = '#FFEDE7DC', roughness = 0.85},
    }},
    {id = 'rings', name = 'Three Orbits', x = -1.7, wall = '#FFD9B79A', words = 'Three rings turn inside each other around a ball, each on the pins of the ring around it.', finishes = {
        {id = 'steel', name = 'Steel', color = '#FFC9CCD0', roughness = 0.28, metallic = 1},
        {id = 'copper', name = 'Copper', color = '#FFD08A66', roughness = 0.32, metallic = 1},
        {id = 'ink', name = 'Ink', color = '#FF343A44', roughness = 0.45},
    }},
    {id = 'knot', name = 'One Line', x = 1.7, wall = '#FF8FA3B8', words = 'A single line crosses itself three times and never ends. The table under it turns.', finishes = {
        {id = 'coral', name = 'Coral', color = '#FFE07A5F', roughness = 0.3},
        {id = 'brass', name = 'Brass', color = '#FFD6A757', roughness = 0.25, metallic = 1},
        {id = 'milk', name = 'Milk', color = '#FFF4EFE6', roughness = 0.35},
    }},
    {id = 'stones', name = 'River Stones', x = 5.1, wall = '#FFC9A5A0', words = 'Five stones rest on each other and sway a little, as if the river still ran around them.', finishes = {
        {id = 'slate', name = 'Slate', color = '#FF6F7A82', roughness = 0.8},
        {id = 'sand', name = 'Sand', color = '#FFD8BF97', roughness = 0.9},
        {id = 'moss', name = 'Moss', color = '#FF75885A', roughness = 0.9},
    }},
}

-- The finish and the motion of each piece by its id.
Collection.state = {}

for _, piece in ipairs(Collection.pieces) do
    Collection.state[piece.id] = {finish = piece.finishes[1], moving = true}
end

function Collection.finish(piece)
    return Collection.state[piece.id].finish
end

function Collection.isMoving(piece)
    return Collection.state[piece.id].moving
end

function Collection.pick(piece, finishId)
    for _, finish in ipairs(piece.finishes) do
        if finish.id == finishId then
            Collection.state[piece.id].finish = finish
        end
    end
    events.emit('pieceChanged', {id = piece.id})
end

-- Gives the piece the finish after the one it wears, and the first one after the last.
function Collection.pickNext(piece)
    local current = Collection.finish(piece)
    for index, finish in ipairs(piece.finishes) do
        if finish == current then
            Collection.pick(piece, piece.finishes[index % #piece.finishes + 1].id)
            return
        end
    end
end

function Collection.setMoving(piece, moving)
    Collection.state[piece.id].moving = moving
    events.emit('pieceChanged', {id = piece.id})
end

function Collection.toggle(piece)
    Collection.setMoving(piece, not Collection.isMoving(piece))
end

-- The piece `steps` places to the right along the hall, which wraps at both ends.
function Collection.neighbor(piece, steps)
    for index, other in ipairs(Collection.pieces) do
        if other == piece then
            return Collection.pieces[(index - 1 + steps) % #Collection.pieces + 1]
        end
    end
end

return Collection
