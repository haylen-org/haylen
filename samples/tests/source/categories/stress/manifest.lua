-- The tests of the category in menu order.
return {
    prefix = 'STR',
    title = 'Stress',
    description = 'How much the engine carries: tens of thousands of sprites, thousands of physics bodies, a streamed map of millions of tiles and a busy interface, each with a readout of the frame time and the counts.',
    tests = {
        {code = 'STR-001', title = 'Many sprites', description = 'A school of tens to hundreds of thousands of animated fish, every one a sprite, drawn in one call through a float buffer, a sprite batch or one table each.', module = 'many-sprites'},
        {code = 'STR-002', title = 'Many bodies', description = 'Thousands of toys of four shapes, every one a physics body, poured into a bin that shakes, with blasts, drawn from one sprite batch.', module = 'many-bodies'},
        {code = 'STR-003', title = 'Streamed map', description = 'A map of 16,384 by 16,384 tiles from a seed, streamed in chunks that build in the background and bake into static batches.', module = 'streamed-map'},
        {code = 'STR-004', title = 'Busy interface', description = 'A dense dashboard of live cards, charts, lists of up to a hundred thousand items, a table and a feed, with the changes per second and the time of the UI.', module = 'busy-interface'},
    },
}
