-- The tests of the category in menu order.
return {
    prefix = 'GEN',
    title = 'Procedural generation',
    description = 'Worlds, critters, monsters and climbing creatures made from a seed and moved by code alone, with legs and bodies that bend on chains.',
    content = {'camera-2d/clouds.png', 'camera-2d/ground.png', 'camera-2d/hills.png'},
    tests = {
        {code = 'GEN-001', dimension = '2d', title = 'World map', description = 'Islands from layered noise with biomes, rivers that run downhill to the sea, towns with generated names and roads that avoid water and mountains.', module = 'world-map'},
        {code = 'GEN-003', dimension = '2d', title = 'Critters', description = 'Bugs of six painted kinds placed by a seed in a garden, which scurry on legs that step in turns and flee the pointer with their antennae laid back.', module = 'critters'},
        {code = 'GEN-007', dimension = '2d', title = 'Spider', description = 'A spider of painted parts whose eight legs step in an alternating wave as it climbs a generated cave and leaps across on a thread.', module = 'spider'},
        {code = 'GEN-008', dimension = '2d', title = 'Centipede', description = 'A centipede of painted beads whose body follows its head on a chain around a generated cave, turning over its own body, on legs that step in a wave.', module = 'centipede'},
        {code = 'GEN-009', dimension = '2d', title = 'Monsters', description = 'Monsters put together from painted parts by a seed, with their bodies, eyes that follow the pointer, mouths, arms and tentacles, which walk or float and roar when touched.', module = 'monsters'},
    },
}
