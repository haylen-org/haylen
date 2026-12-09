-- The tests of the category in menu order.
return {
    prefix = 'TLD',
    title = 'Tiled',
    description = 'Tiled maps of every orientation with their layers, objects, properties, collision, spawning, y sorting, ray casts, worlds and maps built in code.',
    tests = {
        {code = 'TLD-001', dimension = '2d', title = 'Orientations', description = 'Orthogonal, isometric, staggered, hexagonal and oblique maps, with the cell under the pointer.', module = 'orientations'},
        {code = 'TLD-002', dimension = '2d', title = 'Infinite maps', description = 'A map stored in chunks that reach negative cells, panned with the pointer, the keys or a stick.', module = 'infinite'},
        {code = 'TLD-003', dimension = '2d', title = 'Tile animations', description = 'Water, lava, torches, coins and slimes whose tiles play their frames on map time.', module = 'animations'},
        {code = 'TLD-004', dimension = '2d', title = 'Image layers', description = 'A sky, clouds, hills and the ground seen from the side that repeat across the view and scroll at their own parallax, with bushes of a tile layer passing in front.', module = 'image-layers'},
        {code = 'TLD-005', dimension = '2d', title = 'Group layers', description = 'Nested groups that pass their offset, tint, opacity and parallax on to their layers.', module = 'groups'},
        {code = 'TLD-006', dimension = '2d', title = 'Objects and templates', description = 'Every object shape and object templates with their overrides, picked under the pointer.', module = 'objects'},
        {code = 'TLD-007', dimension = '2d', title = 'Properties', description = 'Custom properties of every type on the map, its layers, its objects and its tiles.', module = 'properties'},
        {code = 'TLD-008', dimension = '2d', title = 'Collision', description = 'Physics bodies built from tile collision shapes and collision objects, with sensors and filters.', module = 'collision'},
        {code = 'TLD-009', dimension = '2d', title = 'Spawning', description = 'Entities created from objects by factories keyed by object class.', module = 'spawning'},
        {code = 'TLD-010', dimension = '2d', title = 'Y sorting', description = 'A character walking behind and in front of trees, fences and lamps sorted by their feet.', module = 'ysort'},
        {code = 'TLD-011', dimension = '2d', title = 'Ray casts', description = 'Rays against the cells of a tile layer and the shapes of an object layer, without physics.', module = 'raycasts'},
        {code = 'TLD-012', dimension = '2d', title = 'Worlds', description = 'A world file that places listed maps and maps found by a file name pattern.', module = 'worlds'},
        {code = 'TLD-013', dimension = '2d', title = 'Digging the collision', description = 'Walls dug and built with tile changes while balls bounce, with the merged collision loops traced again around each change.', module = 'digging'},
        {code = 'TLD-014', dimension = '2d', title = 'Maps built in code', description = 'A map made in code with ground filled from a grid, water painted with a corner Wang set and its Tiled JSON.', module = 'built-map'},
        {code = 'TLD-015', dimension = '2d', title = 'Automapping', description = 'A garden painted with plain tiles that the rules of a rule map give shores, random decoration and slimes, with a new seed on every press.', module = 'automapping'},
        {code = 'TLD-016', dimension = '2d', title = 'Layer blend modes', description = 'A map built in code whose water layer lies over the ground with each of the thirteen blend modes of Tiled, from normal, add, multiply and screen to overlay, darken, lighten, the dodges and burns, the lights, difference and exclusion.', module = 'blend-layers'},
    },
}
