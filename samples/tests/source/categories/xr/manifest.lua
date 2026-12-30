-- The tests of the category in menu order.
return {
    prefix = 'XRS',
    title = 'XR',
    description = 'The runtimes of XR with the support of each mode, the sessions of the app with their states, views and spaces, the runtime "inline" of every window, the controllers with their rays, and augmented reality with the camera, the depth, the light, the planes and the hits of a room.',
    content = {'animation-3d/puppet.glb'},
    tests = {
        {code = 'XRS-001', dimension = '2d', title = 'Sessions and the inline runtime', description = 'The support of every mode of XR, an inline session opened and closed with the states it goes through, and the one view that the runtime "inline" gives each frame, drawn from above with its field of view.', module = 'inline'},
        {code = 'XRS-002', dimension = '3d', title = 'Controllers and rays', description = 'Three targets that an immersive session points at, with the controllers at the grips and the beams of their rays, the targets that a ray meets lit and those that a trigger picked marked, and the actions of the app that the runtime reads itself.', module = 'controllers'},
        {code = 'XRS-003', dimension = '3d', title = 'Augmented reality', description = 'A crate and a floor lamp that a session of augmented reality places in a room that a runtime of the plugin "native-demo" makes up, with the image of its camera behind them, the depth of the room hiding the foot of the lamp behind the sideboard, the light of the room on the crates, and a ring on the hits of a ray where a tap places a crate on an anchor.', module = 'augmented-reality'},
        {code = 'XRS-004', dimension = '3d', title = 'The way into XR', description = 'The button of the UI that opens an immersive session and closes it, beside the scene and on a panel of the world, which the rays of the controllers and hands press in the headset to light three lamps, with the panel in the world or as a layer that the runtime composes and captions that greet who enters.', module = 'entering'},
        {code = 'XRS-005', dimension = '3d', title = 'Comfort', description = 'The rig that carries the space of a session through a world larger than the room, with a teleport along an arc, turns in steps or smooth, a walk whose vignette darkens the edges of the view, a standing or seated posture and the way back to the start, seen from outside and through the eyes of the person.', module = 'comfort'},
    },
}
