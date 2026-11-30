-- The tests of the category in menu order.
return {
    prefix = 'G3D',
    title = '3D graphics',
    description = 'Render worlds of meshes drawn through 3D cameras into views among the canvases of 2D.',
    tests = {
        {code = 'G3D-001', title = 'Render worlds', description = 'A ring of turning cubes in opaque, masked and blended materials, moved from a float buffer in one call, with the instances that the camera draws, those it skips and the draw calls of the frame.', module = 'render-worlds'},
    },
}
