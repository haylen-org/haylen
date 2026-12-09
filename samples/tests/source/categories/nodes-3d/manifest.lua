-- The tests of the category in menu order.
return {
    prefix = 'N3D',
    title = '3D nodes',
    description = 'Trees of 3D nodes with parents, world transforms, components, tags, finding, picking, clones as prefabs and saved components.',
    tests = {
        {code = 'N3D-001', dimension = '3d', title = 'Parents and transforms', description = 'A tower crane of 3D nodes that works by itself, whose turret, trolley and hook each change only their local transform while the parts under them ride along, picking up a crate with setParent that keeps its place in the world or its local transform, with a label on each part and the tree in the corner.', module = 'parents'},
        {code = 'N3D-002', dimension = '3d', title = 'Tags, finding and picking', description = 'A garden of beds and plants as 3D nodes whose labels show their tags, where finding a tag rings its plants and lights the tag, a tap picks a plant through a ray cast and shows its path, key, tags and data, the water button adds a tag, the pull button destroys a plant until its key finds nothing and bed B turns off with its plants.', module = 'finding'},
        {code = 'N3D-003', dimension = '3d', title = 'Components and saving', description = 'Two windmills in trees of their own, the left one turned by an animator component and the right one built from its saved components, with a label under each that says whether it turns and the game paused so each tree rests or turns as its process mode says.', module = 'components'},
        {code = 'N3D-004', dimension = '3d', title = 'Clones as prefabs', description = 'A lantern post made once and kept off as a prefab, shown as a ghost on its pedestal, cloned wherever the person taps from the prefab or from the last copy whose swing goes on from its time, under a street that slides and carries its copies or at the root where they stay, with a label on each copy and the counts of the events.', module = 'clones'},
        {code = 'N3D-005', dimension = '3d', title = 'Many nodes', description = 'A flock of up to 6000 birds, each a 3D node under one flock node, moved by one write of their local transforms from a float buffer and placed by one read of their world transforms, with an update that runs on the worker threads past 4096 birds and a flock node that the person drags and turns.', module = 'many-nodes'},
    },
}
