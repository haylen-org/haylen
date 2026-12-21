-- The tests of the category in menu order.
return {
    prefix = 'L3D',
    title = '3D lighting',
    description = 'The lights of a render world in detail: the cones and ranges of spot and point lights and the biases that keep their shadows clean.',
    tests = {
        {code = 'L3D-001', dimension = '3d', title = 'Spot cones and ranges', description = 'A spot light and a lamp over the plinth at dusk, which the person drags, with the inner and the outer angle of the cone of the spot and the range of both lights to set, and rings on the plinth where the cone starts to fade, where it ends and where the reach of the lamp meets the plinth.', module = 'cones'},
        {code = 'L3D-002', dimension = '3d', title = 'Shadow bias', description = 'A slanted roof, a crate and a thin plank under a low sun that the person drags, with the depth bias and the normal bias of its shadows from none, which fills the lit faces with the stripes of shadow acne, to so much that the shadows come loose from what casts them, and a button that brings the defaults back.', module = 'shadow-bias'},
    },
}
