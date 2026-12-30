-- The tests of the category in menu order.
return {
    prefix = 'ANI',
    title = 'Animation',
    description = 'Frame data with boxes, points and events, animated batches, state graphs and skeletons.',
    content = {'camera-2d/clouds.png', 'camera-2d/ground.png', 'camera-2d/hills.png', 'sprites/sheets/walker.png', 'tiled/tiles/terrain.png'},
    tests = {
        {code = 'ANI-001', dimension = '2d', title = 'Frame data', description = 'A punch from an atlas whose hitbox, hand and pivot follow the flips, turns and speed of the fighter, with frame events and a version on ticks.', module = 'frame-data'},
        {code = 'ANI-002', dimension = '2d', title = 'Animated crowd', description = 'Up to 8,000 fighters of one animated batch punching at their own speeds, advanced and drawn with one call each, with waves of jabs.', module = 'crowd'},
        {code = 'ANI-003', dimension = '2d', title = 'State graph', description = 'A walker whose idle, run and attack clips a state graph picks from its speed, facing and an attack trigger, with the graph lit as it runs.', module = 'state-graph'},
        {code = 'ANI-004', dimension = '2d', title = 'Skeletons', description = 'A cutout puppet on a node whose animator crossfades walk and idle through a state graph, waves on a layer, flaps a cape mesh on another, reaches for the pointer and swaps skins.', module = 'skeleton'},
        {code = 'ANI-005', dimension = '2d', title = 'Skeleton modifiers', description = 'A hero whose cape swings behind every step, turn and stop through a modifier that moves its bones after the clips, with wind and a weight that fades it out.', module = 'cape'},
    },
}
