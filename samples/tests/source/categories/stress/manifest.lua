-- The tests of the category in menu order.
return {
    prefix = 'STR',
    title = 'Stress',
    description = 'How much the engine carries: tens of thousands of sprites, thousands of physics bodies, a streamed map of millions of tiles and a busy interface, each with a readout of the frame time and the counts.',
    tests = {
        {code = 'STR-001', dimension = '2d', title = 'Many sprites', description = 'A school of tens to hundreds of thousands of animated fish, every one a sprite, drawn in one call through a float buffer, a sprite batch or one table each.', module = 'many-sprites'},
        {code = 'STR-002', dimension = '2d', title = 'Many bodies', description = 'Thousands of toys of four shapes, every one a physics body, poured into a bin that shakes, with blasts, drawn from one sprite batch.', module = 'many-bodies'},
        {code = 'STR-003', dimension = '2d', title = 'Streamed map', description = 'A map of 16,384 by 16,384 tiles from a seed, streamed in chunks that build in the background and bake into static batches.', module = 'streamed-map'},
        {code = 'STR-004', dimension = '2d', title = 'Busy interface', description = 'A dense dashboard of live cards, charts, lists of up to a hundred thousand items, a table and a feed, with the changes per second and the time of the UI.', module = 'busy-interface'},
        {code = 'STR-005', dimension = '3d', title = 'Many meshes', description = 'A field of up to a hundred thousand spinning tops, gems and balls on the plinth, three meshes with levels of detail, turned every frame from one float buffer in one call, with the toys that the camera draws, those outside its view and a tap that sends a wave through them.', module = 'many-meshes'},
        {code = 'STR-006', dimension = '3d', title = 'Many lights', description = 'A toy town at night with up to a thousand floating lanterns, point and spot lights with glowing bulbs, lit through the light clusters of the view, with their reach, their kind and a tap that calls them, and the lights that the view takes and cuts.', module = 'many-lights'},
        {code = 'STR-007', dimension = '3d', title = 'Crowd', description = 'Up to a thousand walkers crossing a town square around a fountain and planters, a crowd of agents on a baked navigation mesh, posed by one pose batch with one walk clip, whose parts follow their joints from one float buffer, with a tap that calls them and the time of the crowd, the poses and the placing.', module = 'crowd'},
        {code = 'STR-008', dimension = '3d', title = 'Many 3D bodies', description = 'Thousands of toy blocks, balls and pills, every one a rigid body of 3D physics, poured into a bin and blasted apart, read back and placed in two calls as instances of three meshes, so the toys at rest cost the GPU nothing, with the bodies that are awake, the time of the step and of the hand-over.', module = 'many-bodies-3d'},
        {code = 'STR-009', dimension = '3d', title = 'Streamed 3D world', description = 'A hot-air balloon flying over hills, lakes and snowy peaks made from a seed without end, in chunks of land whose heights the task pool samples and whose meshes and trees jobs build as it flies, loaded nearest first and unloaded behind it, with the chunks loaded, building and waiting and the triangles of the land.', module = 'streamed-world', world = true},
    },
}
