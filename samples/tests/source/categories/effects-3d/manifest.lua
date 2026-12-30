-- The tests of the category in menu order.
return {
    prefix = 'E3D',
    title = '3D effects',
    description = 'The particles of 3D in detail: the shapes, spaces and meshes that emitters emit from, the forces that move the particles, what they hit and the observers that act on them.',
    content = {'animation-3d/buddy.glb', 'audio/effects/wood-pickup.ogg'},
    tests = {
        {code = 'E3D-001', dimension = '3d', title = 'Emitter shapes and spaces', description = 'An orb that circles over the plinth and emits slow glowing particles from a point, a sphere, a hemisphere, a box, a cone or a ring of the size and the spread that the person sets, which stay where they were born in the space of the world or travel with the orb in its own space.', module = 'emitter-shapes'},
        {code = 'E3D-002', dimension = '3d', title = 'Forces on particles', description = 'A nozzle that the person drags across the plinth, which sprays glowing particles up in a cone under the gravity, the wind, the damping, the lifetime and the share of its velocity that the person sets, with a burst on top of the stream.', module = 'forces'},
        {code = 'E3D-003', dimension = '3d', title = 'Observers', description = 'A fountain of balls on the plinth whose emitter watches one condition that the person picks, the age, the speed or the distance of a ball, a hit on the plinth, the count of the balls or the time of the cycle, and acts each time it becomes true: it throws sparks there, stops the stream, plays a sound or tells the script, which leaves a ring.', module = 'observers'},
        {code = 'E3D-004', dimension = '3d', title = 'Mesh shapes', description = 'Glowing particles that leave the surface, the inside or the sharp edges of a mesh of glass that the person picks, a gem that turns, a gear that turns or a character that walks, whose shape follows its pose.', module = 'mesh-shapes'},
        {code = 'E3D-005', dimension = '3d', title = 'Collision', description = 'A shower of glowing particles over the plinth that hits a flat floor, the walls of a box, the heights of dunes, the distance field of three toys, the bodies of the toys in a physics world or the depth of the view that shows them, and then bounces, sticks or dies, with the speed that a bounce keeps and the friction that the person sets.', module = 'collision'},
    },
}
