-- The tests of the category in menu order.
return {
    prefix = 'P3D',
    title = 'Physics 3D',
    description = 'Bodies and shapes, queries, joints, characters, vehicles and the physics of glTF files, then the common problems of 3D physics next to their solutions, each world drawn from the side.',
    tests = {
        {code = 'P3D-001', title = 'Bodies and shapes', description = 'Bodies of every kind of shape that fall onto a ramp, a kinematic paddle that knocks them about, and bodies that fall asleep once they rest.', module = 'bodies-shapes'},
        {code = 'P3D-002', title = 'Queries', description = 'A ray that finds the first body it meets, a ball cast that stops where it first touches and a sphere that lists every body and sensor it overlaps.', module = 'queries'},
        {code = 'P3D-003', title = 'Joints', description = 'A windmill on a hinge motor, a piston on a slider motor, a chain of point joints, a weight on a soft distance spring and a shelf on a fixed joint that breaks.', module = 'joints'},
        {code = 'P3D-004', title = 'Characters', description = 'A character that the world moves by its shape next to a rigid character that the solver moves, on slopes, stairs, a lift and a crate.', module = 'characters'},
        {code = 'P3D-005', title = 'Vehicles', description = 'A car with an engine, a gearbox and a suspension next to a tank on its tracks, both over bumps and a ramp.', module = 'vehicles'},
        {code = 'P3D-006', title = 'Physics of glTF files', description = 'The colliders, bodies, materials, joint and trigger zone of a glTF file added to a world where its nodes stand.', module = 'gltf-physics'},
        {code = 'P3D-007', title = 'Tunneling', description = 'Fast balls that pass through a thin wall in jumps of one step next to balls of linear cast that stop at it.', module = 'tunneling'},
        {code = 'P3D-008', title = 'Edges inside meshes', description = 'Crates that hop over the edges between the triangles of a flat mesh next to crates that slide smoothly with enhanced internal edge removal.', module = 'internal-edges'},
        {code = 'P3D-009', title = 'Stacks', description = 'A stack under a heavy crate solved with two passes, which drifts apart, next to a stack of close masses solved with ten passes, which falls asleep.', module = 'stacks'},
        {code = 'P3D-010', title = 'Stretchy joints', description = 'A chain of light links that stretches under a heavy weight next to one that a distance joint holds at its length.', module = 'stretchy-joints'},
        {code = 'P3D-011', title = 'Slopes and steps', description = 'A pushed body that slides back down a slope and stalls at a stair next to a character that stands on the slope and steps up the stairs.', module = 'slopes-steps'},
        {code = 'P3D-012', title = 'Moving platforms', description = 'A platform that jumps to its place and drops its crates next to a platform moved by velocity that carries them.', module = 'moving-platforms'},
        {code = 'P3D-013', title = 'Fast rotation', description = 'A rotor that the default max angular speed holds back next to one whose limit was raised and that follows its motor.', module = 'fast-rotation'},
        {code = 'P3D-014', title = 'Scale and units', description = 'A crate built in centimeters that falls ten times slower than a real one next to the same crate in meters.', module = 'units'},
    },
}
