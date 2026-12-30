-- The tests of the category in menu order.
return {
    prefix = 'PRC',
    title = 'Procedural generation 3D',
    description = 'Solids, worlds and models that code makes from a few options and a seed, and that the person changes while the app runs.',
    content = {'shaders/noise-board.shader'},
    tests = {
        {code = 'PRC-001', dimension = '3d', title = 'Digging', description = 'A grassy rock with a tunnel on the plinth, a solid of a distance field that the person digs, piles up and paints where a tap lands, with the radius and the blend of the edit and the two methods that build its surface, while only the regions that an edit touched build their meshes again.', module = 'digging'},
        {code = 'PRC-002', dimension = '3d', title = 'Blocks', description = 'An island of 32 by 32 blocks cut like a slice of cake, with grass, earth, stone, veins of ore and caves, that the person digs and builds block by block, with the shade in the corners and the joining of equal faces to set, while only the chunks that a change touches build their meshes again.', module = 'voxels'},
        {code = 'PRC-003', dimension = '3d', title = 'Erosion', description = 'A mountain of noise that twelve showers of rain wear into gullies and fans of sand, in the colors of what the rain took and left, with the noise, the rain and the steepest slope to set, beside two boards with the same kind of noise, one read from a texture and one computed by a shader.', module = 'erosion'},
        {code = 'PRC-004', dimension = '3d', title = 'Tiles that fit', description = 'A town of ten kinds of tiles that Wave Function Collapse fits together by the names on their sides, so every door opens on a road, grown around the towers and gardens that the person asks for with a tap.', module = 'tiles'},
        {code = 'PRC-005', dimension = '3d', title = 'City', description = 'A district about 400 meters wide in its true size, with an avenue, streets, sidewalks and lots planned from its outline, towers in the middle and houses around them, one lot marked with its front, and the bend of the streets, the size of the lots and the seed to set.', module = 'city', world = true},
    },
}
