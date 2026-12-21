-- The tests of the category in menu order.
return {
    prefix = 'TER',
    title = 'Terrain',
    description = 'Terrains of heights that people sculpt, cut holes in, ask about, scatter over and stream as tiles around a viewer.',
    tests = {
        {code = 'TER-001', dimension = '3d', title = 'Sculpting', description = 'A square of hills on the plinth that the person raises, lowers, smooths and flattens with a brush of any radius, strength and falloff where a tap lands, and undoes and redoes stroke by stroke, while only the chunks that a stroke touched build their meshes again.', module = 'sculpting'},
        {code = 'TER-002', dimension = '3d', title = 'Holes and queries', description = 'A square of hills where a tap cuts a hole or closes it, under a drone that the person drags, whose ray finds the ground through a ray cast of the terrain while a cone stands along the normal of the ground under it, and falls through to the plinth over a hole, where the terrain answers no height and no normal.', module = 'holes'},
        {code = 'TER-003', dimension = '3d', title = 'Streamed tiles', description = 'A rover that drives a wide loop over a land of terrain tiles that stream around it, nearest first and a few in each frame, shaded in a checker, inside a load radius and an unload radius that the person picks and that rings over the rover show, with the speed of the rover to set.', module = 'streamed-tiles', world = true},
        {code = 'TER-004', dimension = '3d', title = 'Scatter by density', description = 'A square of hills whose density map the person grows or clears with a tap, over which the terrain scatters rocks as one batch, with the spacing of the cells, the steepest slope, rocks that stand up or lean with the ground and a new seed to set.', module = 'scatter'},
    },
}
