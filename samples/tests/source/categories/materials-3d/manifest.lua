-- The tests of the category in menu order.
return {
    prefix = 'M3D',
    title = '3D materials',
    description = 'The standard material of 3D in detail: handles that share one material, its color, metal, roughness, glow and model, and alpha masks on surfaces seen from both sides.',
    tests = {
        {code = 'M3D-001', dimension = '3d', title = 'Shared materials', description = 'A ball and a knot that draw with one material and a teapot with a material of its own, where a tap picks a material, an outline marks every solid that draws with it, and its color, metallic share, roughness, glow and model change on every solid that shares it at once.', module = 'shared-materials'},
        {code = 'M3D-002', dimension = '3d', title = 'Alpha masks and both sides', description = 'Two wooden screens of round holes that draw with one material, one with its front and one with its back toward the camera, with the alpha mode, the cutoff that sizes the holes in the screens and in their shadows, and both sides to set.', module = 'masks'},
    },
}
