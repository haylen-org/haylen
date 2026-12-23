-- The tests of the category in menu order.
return {
    prefix = 'NOD',
    title = 'Nodes',
    description = 'Retained trees of 2D nodes with parenting, culling, prefabs and saved descriptions.',
    tests = {
        {code = 'NOD-001', dimension = '2d', title = 'Node tree', description = 'Tanks of one prefab whose turrets aim at the pointer and wheels turn, culled as the camera pans, added, destroyed, hidden and saved.', module = 'tree'},
        {code = 'NOD-002', dimension = '2d', title = 'Prefabs in prefabs', description = 'A camp file that names the tank file three times and changes each tank, a bigger leader, a scout without a turret and a guard with its barrel up, built over frames and shown once it stands whole, and a save of an older version that loads and names the change that found no node.', module = 'prefabs'},
    },
}
