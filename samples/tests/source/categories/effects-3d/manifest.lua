-- The tests of the category in menu order.
return {
    prefix = 'E3D',
    title = '3D effects',
    description = 'The particles of 3D in detail: the shapes and spaces that emitters emit from and the forces that move the particles.',
    tests = {
        {code = 'E3D-001', dimension = '3d', title = 'Emitter shapes and spaces', description = 'An orb that circles over the plinth and emits slow glowing particles from a point, a sphere, a hemisphere, a box, a cone or a ring of the size and the spread that the person sets, which stay where they were born in the space of the world or travel with the orb in its own space.', module = 'emitter-shapes'},
        {code = 'E3D-002', dimension = '3d', title = 'Forces on particles', description = 'A nozzle that the person drags across the plinth, which sprays glowing particles up in a cone under the gravity, the wind, the damping, the lifetime and the share of its velocity that the person sets, with a burst on top of the stream.', module = 'forces'},
    },
}
