-- The tests of the category in menu order.
return {
    prefix = 'GEN',
    title = 'Procedural generation',
    description = 'Worlds, people, critters, monsters and climbing creatures made from a seed and moved by code alone, with legs and bodies that bend on chains.',
    tests = {
        {code = 'GEN-001', dimension = '2d', title = 'World map', description = 'Islands from layered noise with biomes, rivers that run downhill to the sea, towns with generated names and roads that avoid water and mountains.', module = 'world-map'},
        {code = 'GEN-002', dimension = '2d', title = 'Characters', description = 'A crowd of people built from a seed, with their build, skin, hair, face, clothes and accessories, whose arms bend on chains to wave at the pointer.', module = 'characters'},
        {code = 'GEN-003', dimension = '2d', title = 'Critters', description = 'Bugs built from a seed with their bodies, colors, legs, antennae and wings, which scurry on legs that step in turns and flee the pointer.', module = 'critters'},
        {code = 'GEN-004', dimension = '2d', title = 'Monsters', description = 'Monsters built from a seed with their bodies, eyes, mouths, horns, spikes, legs and tentacles, which walk or float and roar when touched.', module = 'monsters'},
        {code = 'GEN-005', dimension = '2d', title = 'Spider', description = 'A spider seen from the side whose eight legs step in an alternating wave as it climbs a generated cave and leaps across on a thread.', module = 'spider'},
        {code = 'GEN-006', dimension = '2d', title = 'Centipede', description = 'A centipede whose body follows its head on a chain around a generated cave, turning over its own body, on legs that step in a wave.', module = 'centipede'},
    },
}
