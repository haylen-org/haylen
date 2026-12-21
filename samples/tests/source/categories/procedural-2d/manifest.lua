-- The tests of the category in menu order.
return {
    prefix = 'GEN',
    title = 'Procedural generation',
    description = 'Worlds and critters made from a seed and moved by code alone, with legs and bodies that bend on chains.',
    tests = {
        {code = 'GEN-001', dimension = '2d', title = 'World map', description = 'Islands from layered noise with biomes, rivers that run downhill to the sea, towns with generated names and roads that avoid water and mountains.', module = 'world-map'},
        {code = 'GEN-003', dimension = '2d', title = 'Critters', description = 'Bugs built from a seed with their bodies, colors, legs, antennae and wings, which scurry on legs that step in turns and flee the pointer.', module = 'critters'},
    },
}
