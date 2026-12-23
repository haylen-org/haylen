-- The tests of the category in menu order.
return {
    prefix = 'PRC',
    title = 'Procedural generation 3D',
    description = 'Solids, worlds and models that code makes from a few options and a seed, and that the person changes while the app runs.',
    tests = {
        {code = 'PRC-001', dimension = '3d', title = 'Digging', description = 'A grassy rock with a tunnel on the plinth, a solid of a distance field that the person digs, piles up and paints where a tap lands, with the radius and the blend of the edit and the two methods that build its surface, while only the regions that an edit touched build their meshes again.', module = 'digging'},
    },
}
